//Thoriq Al Maududi 13224054
//Analisis log CSV
#include "pc_analyzer.h"
#include "../../arduino/src/geofence/alert_fsm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <errno.h>

typedef struct {
    uint32_t time_sec;
    int32_t raw_lat_e6;
    int32_t raw_lon_e6;
    int32_t filt_lat_e6;
    int32_t filt_lon_e6;
    uint8_t fix;
    uint8_t geofence;
    uint8_t state;
    uint8_t warn;
    uint8_t emerg;
    uint8_t jump;
    uint32_t gap;
    uint32_t speed;
} LogRow;

//Parsing satu baris
static void parse_log_row(const char *line, LogRow *row, uint8_t *ok) {
    int64_t values[13];
    unsigned int i;
    const char *p = line;
    char *end;
    *ok = 0U;
    if (!line || !row) return;
    for (i = 0U; i < 13U; ++i) {
        long long v;
        if (!isdigit((unsigned char)*p) && *p != '-') return;
        errno = 0;
        v = strtoll(p, &end, 10);
        if (errno == ERANGE || end == p) return;
        values[i] = v;
        if (i < 12U) {
            if (*end != ',') return;
            p = end + 1;
        } else {
            while (*end == '\r' || *end == '\n') ++end;
            if (*end != '\0') return;
        }
    }
    if (values[0] < 0 || values[0] >= 86400 || values[11] < 0 ||
        values[11] > UINT32_MAX || values[12] < 0 || values[12] > UINT16_MAX) return;
    for (i = 1U; i <= 4U; ++i) {
        int64_t limit = (i % 2U) ? 90000000 : 180000000;
        if (values[i] < -limit || values[i] > limit) return;
    }
    for (i = 5U; i <= 10U; ++i) {
        if (values[i] < 0 || values[i] > (i == 7U ? 2 : 1)) return;
    }
    row->time_sec = (uint32_t)values[0];
    row->raw_lat_e6 = (int32_t)values[1]; row->raw_lon_e6 = (int32_t)values[2];
    row->filt_lat_e6 = (int32_t)values[3]; row->filt_lon_e6 = (int32_t)values[4];
    row->fix = (uint8_t)values[5]; row->geofence = (uint8_t)values[6];
    row->state = (uint8_t)values[7]; row->warn = (uint8_t)values[8];
    row->emerg = (uint8_t)values[9]; row->jump = (uint8_t)values[10];
    row->gap = (uint32_t)values[11]; row->speed = (uint32_t)values[12];
    *ok = 1U;
}

//Selisih waktu detik
static void elapsed_sec(uint32_t t_start, uint32_t t_end, uint32_t *out_dt) {
    if (t_end >= t_start) {
        *out_dt = t_end - t_start;
    } else {
        *out_dt = (86400UL - t_start) + t_end;
    }
}

//Hitung jarak meter
static void dist_meters(double lat1_e6, double lon1_e6, double lat2_e6, double lon2_e6, double *out_m) {
    double dy = (lat2_e6 - lat1_e6) * 0.111132;
    double dx = (lon2_e6 - lon1_e6) * 0.110516;
    *out_m = sqrt(dx * dx + dy * dy);
}

//Baca poligon CSV
void pc_load_polygon_csv(const char *path, GeoPoint *pts, uint16_t max_pts, uint16_t *out_count) {
    FILE *fp;
    char line[128];
    uint16_t cnt = 0U;

    if (out_count != 0) {
        *out_count = 0U;
    }
    if (path == 0 || pts == 0 || out_count == 0 || max_pts == 0U) {
        return;
    }
    fp = fopen(path, "r");
    if (fp == 0) {
        return;
    }
    while (fgets(line, sizeof(line), fp) != 0) {
        unsigned int vid = 0U;
        long la = 0L;
        long lo = 0L;
        if (strncmp(line, "vertex_id,", 10) == 0 || line[0] == '#') {
            continue;
        }
        if (sscanf(line, "%u,%ld,%ld", &vid, &la, &lo) == 3) {
            if (cnt < max_pts) {
                pts[cnt].lat_e6 = (int32_t)la;
                pts[cnt].lon_e6 = (int32_t)lo;
                cnt++;
            }
        }
    }
    fclose(fp);
    *out_count = cnt;
}

//Klasifikasi valid untuk boundary yang sudah dikonfigurasi.
//CSV lama tidak punya has_position/decision_valid; fix && !jump adalah proxy.
static void decision_valid(const LogRow *row, uint8_t *valid) {
    *valid = (uint8_t)(row->fix && !row->jump);
}

//Ringkasan latensi per transisi, bukan per baris alarm.
static void add_latency(uint32_t dt, uint32_t *count, uint32_t *first,
                        uint32_t *min, uint32_t *max, double *mean) {
    if (*count == 0U) *first = *min = *max = dt;
    if (dt < *min) *min = dt;
    if (dt > *max) *max = dt;
    ++*count;
    *mean += ((double)dt - *mean) / (double)*count;
}

//Analisis file log
void pc_analyze_csv(const char *csv_path, AnalysisSummary *summary, uint8_t *ok) {
    FILE *fp;
    char line[256];
    LogRow row;
    uint8_t row_ok, usable;
    double sum_rlat = 0.0, sum_rlon = 0.0, sum_flat = 0.0, sum_flon = 0.0;
    double mean_rlat = 0.0, mean_rlon = 0.0, mean_flat = 0.0, mean_flon = 0.0;
    double sum_rsq = 0.0, sum_fsq = 0.0;
    uint32_t n = 0U, first_exit_time = 0U, dt;
    uint8_t outside_active = 0U, inside_streak = 0U;
    uint8_t prev_known = 0U, prev_warn = 0U, prev_emerg = 0U;
    uint8_t warn_rise, emerg_rise;

    if (ok != 0) *ok = 0U;
    if (csv_path == 0 || summary == 0 || ok == 0) return;
    memset(summary, 0, sizeof(*summary));
    fp = fopen(csv_path, "r");
    if (fp == 0) return;

    while (fgets(line, sizeof(line), fp) != 0) {
        parse_log_row(line, &row, &row_ok);
        if (!row_ok) {
            // A missing/corrupt data row cannot establish continuity.
            if (line[0] != '#' && line[0] != '\n' && line[0] != '\r' &&
                strncmp(line, "time_sec,", 9) != 0) {
                ++summary->malformed_rows;
                outside_active = inside_streak = prev_known = 0U;
            }
            continue;
        }
        ++summary->total_rows;
        if (row.gap > summary->max_gap_sec) summary->max_gap_sec = row.gap;
        if (row.warn) ++summary->warning_rows;
        if (row.emerg) ++summary->emergency_rows;
        if (row.jump) ++summary->jump_rows;
        if (row.fix) ++summary->valid_fix_rows;
        else ++summary->nofix_rows;

        // Never infer a new alarm from an already-active first row.
        warn_rise = (uint8_t)(prev_known && !prev_warn && row.warn);
        emerg_rise = (uint8_t)(prev_known && !prev_emerg && row.emerg);
        if (warn_rise) ++summary->warn_event_count;
        if (emerg_rise) ++summary->emerg_event_count;
        decision_valid(&row, &usable);
        if (!usable) {
            ++summary->unknown_rows;
            outside_active = inside_streak = 0U;
        } else {
            ++n;
            sum_rlat += row.raw_lat_e6; sum_rlon += row.raw_lon_e6;
            sum_flat += row.filt_lat_e6; sum_flon += row.filt_lon_e6;
            if (row.geofence) {
                ++summary->inside_rows;
                outside_active = 0U;
                if (inside_streak < ALERT_WARN_COUNT) ++inside_streak;
                if (warn_rise || emerg_rise) ++summary->inside_alarm_onset_count;
                else if (row.warn || row.emerg) {
                    if (inside_streak < ALERT_WARN_COUNT) ++summary->recovery_alarm_rows;
                    else ++summary->inside_alarm_overrun_rows;
                }
                if (prev_known && prev_warn && !row.warn && !row.emerg)
                    ++summary->recovery_event_count;
            } else {
                ++summary->outside_rows;
                inside_streak = 0U;
                if (!outside_active) {
                    outside_active = 1U;
                    first_exit_time = row.time_sec;
                }
                if (warn_rise || emerg_rise) {
                    elapsed_sec(first_exit_time, row.time_sec, &dt);
                    if (warn_rise) add_latency(dt, &summary->warn_latency_count,
                        &summary->warn_latency_sec, &summary->warn_latency_min_sec,
                        &summary->warn_latency_max_sec, &summary->warn_latency_mean_sec);
                    if (emerg_rise) add_latency(dt, &summary->emerg_latency_count,
                        &summary->emerg_latency_sec, &summary->emerg_latency_min_sec,
                        &summary->emerg_latency_max_sec, &summary->emerg_latency_mean_sec);
                }
            }
        }
        prev_warn = row.warn; prev_emerg = row.emerg; prev_known = 1U;
    }
    summary->has_warn_latency = (uint8_t)(summary->warn_latency_count != 0U);
    summary->has_emerg_latency = (uint8_t)(summary->emerg_latency_count != 0U);
    if (n) {
        mean_rlat = sum_rlat / n; mean_rlon = sum_rlon / n;
        mean_flat = sum_flat / n; mean_flon = sum_flon / n;
    }
    rewind(fp);
    while (fgets(line, sizeof(line), fp) != 0) {
        double d_m;
        parse_log_row(line, &row, &row_ok);
        if (!row_ok) continue;
        decision_valid(&row, &usable);
        if (!usable) continue;
        dist_meters(row.filt_lat_e6, row.filt_lon_e6, mean_flat, mean_flon, &d_m);
        sum_fsq += d_m * d_m;
        if (d_m > summary->filt_max_dev_m) summary->filt_max_dev_m = d_m;
        dist_meters(row.raw_lat_e6, row.raw_lon_e6, mean_rlat, mean_rlon, &d_m);
        sum_rsq += d_m * d_m;
        if (d_m > summary->raw_max_dev_m) summary->raw_max_dev_m = d_m;
    }
    fclose(fp);
    if (n) {
        summary->filt_rms_m = sqrt(sum_fsq / n);
        summary->raw_rms_m = sqrt(sum_rsq / n);
    }
    *ok = 1U;
}

//Tulis laporan TXT
void pc_write_report_txt(const char *out_path, const AnalysisSummary *summary, uint8_t *ok) {
    FILE *fp;
    if (ok != 0) {
        *ok = 0U;
    }
    if (out_path == 0 || summary == 0 || ok == 0) {
        return;
    }
    fp = fopen(out_path, "w");
    if (fp == 0) {
        return;
    }
    fprintf(fp, "=== LAPORAN ANALISIS TRACKER ===\n");
    fprintf(fp, "Total baris       : %lu\n", (unsigned long)summary->total_rows);
    fprintf(fp, "Baris CSV rusak (diabaikan): %lu\n", (unsigned long)summary->malformed_rows);
    fprintf(fp, "Valid fix         : %lu\n", (unsigned long)summary->valid_fix_rows);
    fprintf(fp, "No-fix            : %lu\n", (unsigned long)summary->nofix_rows);
    fprintf(fp, "Jump ditolak      : %lu\n", (unsigned long)summary->jump_rows);
    fprintf(fp, "Di dalam geofence : %lu\n", (unsigned long)summary->inside_rows);
    fprintf(fp, "Di luar geofence  : %lu\n", (unsigned long)summary->outside_rows);
    fprintf(fp, "Baris warning     : %lu\n", (unsigned long)summary->warning_rows);
    fprintf(fp, "Baris emergency   : %lu\n", (unsigned long)summary->emergency_rows);
    fprintf(fp, "Unknown geofence  : %lu\n", (unsigned long)summary->unknown_rows);
    fprintf(fp, "Alarm saat recovery (baris): %lu\n", (unsigned long)summary->recovery_alarm_rows);
    fprintf(fp, "Alarm baru saat inside (event, bukan ground truth): %lu\n", (unsigned long)summary->inside_alarm_onset_count);
    fprintf(fp, "Alarm inside >=%u sampel (baris): %lu\n", (unsigned)ALERT_WARN_COUNT, (unsigned long)summary->inside_alarm_overrun_rows);
    fprintf(fp, "Event warning/emergency/recovery: %lu/%lu/%lu\n",
        (unsigned long)summary->warn_event_count, (unsigned long)summary->emerg_event_count,
        (unsigned long)summary->recovery_event_count);
    fprintf(fp, "False warning fisik: N/A (perlu ground truth)\n");
    fprintf(fp, "Gap maksimum (s)  : %lu\n", (unsigned long)summary->max_gap_sec);
    fprintf(fp, "RMS: sampel fix && !jump; terhadap centroid masing-masing, bukan error absolut.\n");
    if (summary->inside_rows || summary->outside_rows) {
        fprintf(fp, "Sebaran RMS raw   : %.3f m (max %.3f m)\n", summary->raw_rms_m, summary->raw_max_dev_m);
        fprintf(fp, "Sebaran RMS filt  : %.3f m (max %.3f m)\n", summary->filt_rms_m, summary->filt_max_dev_m);
    } else {
        fprintf(fp, "Sebaran RMS raw/filt: N/A (tidak ada sampel diterima)\n");
    }
    if (summary->has_warn_latency) {
        fprintf(fp, "Latensi warning   : first %lu s; n=%lu; min=%lu; max=%lu; mean=%.2f s\n",
            (unsigned long)summary->warn_latency_sec, (unsigned long)summary->warn_latency_count,
            (unsigned long)summary->warn_latency_min_sec, (unsigned long)summary->warn_latency_max_sec,
            summary->warn_latency_mean_sec);
    } else {
        fprintf(fp, "Latensi warning   : N/A\n");
    }
    if (summary->has_emerg_latency) {
        fprintf(fp, "Latensi emergency : first %lu s; n=%lu; min=%lu; max=%lu; mean=%.2f s\n",
            (unsigned long)summary->emerg_latency_sec, (unsigned long)summary->emerg_latency_count,
            (unsigned long)summary->emerg_latency_min_sec, (unsigned long)summary->emerg_latency_max_sec,
            summary->emerg_latency_mean_sec);
    } else {
        fprintf(fp, "Latensi emergency : N/A\n");
    }
    fprintf(fp, "Latensi relatif terhadap awal streak outside valid sebelum transisi baru.\n");
    fclose(fp);
    *ok = 1U;
}

//Petakan koordinat piksel
static void map_to_svg(int32_t lat_e6, int32_t lon_e6, int32_t min_lat, int32_t max_lat, int32_t min_lon, int32_t max_lon, double w, double h, double pad, double *x, double *y) {
    double span_lon = ((double)max_lon - min_lon) * 0.110516;
    double span_lat = ((double)max_lat - min_lat) * 0.111132;
    double scale = fmin((w - 2.0 * pad) / fmax(span_lon, 1.0),
                        (h - 2.0 * pad) / fmax(span_lat, 1.0));
    *x = w / 2.0 + (((double)lon_e6 - min_lon) * 0.110516 - span_lon / 2.0) * scale;
    *y = h / 2.0 - (((double)lat_e6 - min_lat) * 0.111132 - span_lat / 2.0) * scale;
}

//Buat plot SVG
void pc_generate_svg(const char *csv_path, const GeoPoint *poly, uint16_t poly_count, const char *svg_path, uint8_t *ok) {
    FILE *in_fp;
    FILE *out_fp;
    char line[256];
    LogRow row;
    uint8_t row_ok = 0U;
    uint8_t has_bounds = 0U;
    int32_t min_lat = 0L;
    int32_t max_lat = 0L;
    int32_t min_lon = 0L;
    int32_t max_lon = 0L;
    int32_t pad_lat;
    int32_t pad_lon;
    uint16_t i;
    const double width = 800.0;
    const double height = 600.0;
    const double margin = 40.0;
    double px = 0.0;
    double py = 0.0;
    uint8_t path_open = 0U;

    if (ok != 0) {
        *ok = 0U;
    }
    if (csv_path == 0 || svg_path == 0 || ok == 0) {
        return;
    }

    for (i = 0U; poly != 0 && i < poly_count; i++) {
        if (!has_bounds) {
            min_lat = max_lat = poly[i].lat_e6;
            min_lon = max_lon = poly[i].lon_e6;
            has_bounds = 1U;
        } else {
            if (poly[i].lat_e6 < min_lat) { min_lat = poly[i].lat_e6; }
            if (poly[i].lat_e6 > max_lat) { max_lat = poly[i].lat_e6; }
            if (poly[i].lon_e6 < min_lon) { min_lon = poly[i].lon_e6; }
            if (poly[i].lon_e6 > max_lon) { max_lon = poly[i].lon_e6; }
        }
    }

    in_fp = fopen(csv_path, "r");
    if (in_fp == 0) {
        return;
    }
    while (fgets(line, sizeof(line), in_fp) != 0) {
        parse_log_row(line, &row, &row_ok);
        if (!row_ok || !row.fix) {
            continue;
        }
        if (!has_bounds) {
            min_lat = max_lat = row.filt_lat_e6;
            min_lon = max_lon = row.filt_lon_e6;
            has_bounds = 1U;
        }
        if (row.filt_lat_e6 < min_lat) { min_lat = row.filt_lat_e6; }
        if (row.filt_lat_e6 > max_lat) { max_lat = row.filt_lat_e6; }
        if (row.filt_lon_e6 < min_lon) { min_lon = row.filt_lon_e6; }
        if (row.filt_lon_e6 > max_lon) { max_lon = row.filt_lon_e6; }
        {
            if (row.raw_lat_e6 < min_lat) { min_lat = row.raw_lat_e6; }
            if (row.raw_lat_e6 > max_lat) { max_lat = row.raw_lat_e6; }
            if (row.raw_lon_e6 < min_lon) { min_lon = row.raw_lon_e6; }
            if (row.raw_lon_e6 > max_lon) { max_lon = row.raw_lon_e6; }
        }
    }

    if (!has_bounds) {
        fclose(in_fp);
        return;
    }

    pad_lat = (max_lat - min_lat) / 15L + 100L;
    pad_lon = (max_lon - min_lon) / 15L + 100L;
    min_lat -= pad_lat;
    max_lat += pad_lat;
    min_lon -= pad_lon;
    max_lon += pad_lon;

    out_fp = fopen(svg_path, "w");
    if (out_fp == 0) {
        fclose(in_fp);
        return;
    }

    fprintf(out_fp, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"800\" height=\"600\" viewBox=\"0 0 800 600\">\n");
    fprintf(out_fp, "<rect width=\"800\" height=\"600\" fill=\"#f8fafc\"/>\n");

    if (poly != 0 && poly_count >= 3U) {
        fprintf(out_fp, "<polygon fill=\"#dbeafe\" fill-opacity=\"0.45\" stroke=\"#2563eb\" stroke-width=\"2\" points=\"");
        for (i = 0U; i < poly_count; i++) {
            map_to_svg(poly[i].lat_e6, poly[i].lon_e6, min_lat, max_lat, min_lon, max_lon, width, height, margin, &px, &py);
            fprintf(out_fp, "%.2f,%.2f ", px, py);
        }
        fprintf(out_fp, "\"/>\n");
    }

    rewind(in_fp);
    while (fgets(line, sizeof(line), in_fp) != 0) {
        parse_log_row(line, &row, &row_ok);
        if (!row_ok || !row.fix || row.jump) {
            if (path_open) { fprintf(out_fp, "\"/>\n"); path_open = 0U; }
            continue;
        }
        if (!path_open) {
            fprintf(out_fp, "<polyline fill=\"none\" stroke=\"#16a34a\" stroke-width=\"2.5\" points=\"");
            path_open = 1U;
        }
        map_to_svg(row.filt_lat_e6, row.filt_lon_e6, min_lat, max_lat, min_lon, max_lon, width, height, margin, &px, &py);
        fprintf(out_fp, "%.2f,%.2f ", px, py);
    }
    if (path_open) fprintf(out_fp, "\"/>\n");

    rewind(in_fp);
    while (fgets(line, sizeof(line), in_fp) != 0) {
        parse_log_row(line, &row, &row_ok);
        if (!row_ok || !row.fix) {
            continue;
        }
        {
            map_to_svg(row.raw_lat_e6, row.raw_lon_e6, min_lat, max_lat, min_lon, max_lon, width, height, margin, &px, &py);
            if (row.jump) {
                fprintf(out_fp, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"3.5\" fill=\"#a855f7\" opacity=\"0.8\"/>\n", px, py);
            } else {
                fprintf(out_fp, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"2.5\" fill=\"#64748b\" opacity=\"0.7\"/>\n", px, py);
            }
        }
        if (row.jump) continue;
        map_to_svg(row.filt_lat_e6, row.filt_lon_e6, min_lat, max_lat, min_lon, max_lon, width, height, margin, &px, &py);
        if (row.emerg) {
            fprintf(out_fp, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"4.5\" fill=\"#dc2626\"/>\n", px, py);
        } else if (row.warn) {
            fprintf(out_fp, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"4\" fill=\"#f59e0b\"/>\n", px, py);
        }
    }

    fprintf(out_fp, "<rect x=\"12\" y=\"12\" width=\"210\" height=\"126\" rx=\"6\" fill=\"#ffffff\" stroke=\"#cbd5e1\"/>\n");
    fprintf(out_fp, "<circle cx=\"28\" cy=\"30\" r=\"4\" fill=\"#2563eb\"/><text x=\"40\" y=\"34\" font-size=\"12\" font-family=\"sans-serif\">Geofence Ganesha</text>\n");
    fprintf(out_fp, "<circle cx=\"28\" cy=\"48\" r=\"4\" fill=\"#64748b\"/><text x=\"40\" y=\"52\" font-size=\"12\" font-family=\"sans-serif\">Raw GPS</text>\n");
    fprintf(out_fp, "<circle cx=\"28\" cy=\"66\" r=\"4\" fill=\"#16a34a\"/><text x=\"40\" y=\"70\" font-size=\"12\" font-family=\"sans-serif\">Jalur Terfilter</text>\n");
    fprintf(out_fp, "<circle cx=\"28\" cy=\"84\" r=\"4\" fill=\"#f59e0b\"/><text x=\"40\" y=\"88\" font-size=\"12\" font-family=\"sans-serif\">Warning</text>\n");
    fprintf(out_fp, "<circle cx=\"28\" cy=\"102\" r=\"4\" fill=\"#dc2626\"/><text x=\"40\" y=\"106\" font-size=\"12\" font-family=\"sans-serif\">Emergency</text>\n");
    fprintf(out_fp, "<circle cx=\"28\" cy=\"120\" r=\"4\" fill=\"#a855f7\"/><text x=\"40\" y=\"124\" font-size=\"12\" font-family=\"sans-serif\">Jump ditolak</text>\n");
    fprintf(out_fp, "</svg>\n");

    fclose(in_fp);
    fclose(out_fp);
    *ok = 1U;
}
