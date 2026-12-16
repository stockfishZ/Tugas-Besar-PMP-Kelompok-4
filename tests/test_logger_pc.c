//Thoriq Al Maududi 13224054
//Uji logger dan PC
#include <stdio.h>
#include <string.h>
#include "common/types.h"
#include "gps/gps_parser.h"
#include "gps/gps_filter.h"
#include "geofence/geofence.h"
#include "geofence/alert_fsm.h"
#include "logger/logger.h"
#include "pc_analyzer.h"

static uint32_t g_checks = 0UL;
static uint32_t g_failed = 0UL;

//Cek kondisi uji
static void check_ok(int cond, const char *name) {
    g_checks++;
    if (!cond) {
        g_failed++;
        printf("FAIL: %s\n", name);
    }
}

//Buat kalimat NMEA
static void build_rmc(char *dst, size_t sz, uint32_t t_sec, char status, int32_t lat_e6, int32_t lon_e6, uint8_t bad_cs) {
    uint32_t hh = (t_sec / 3600UL) % 24UL;
    uint32_t mm = (t_sec % 3600UL) / 60UL;
    uint32_t ss = t_sec % 60UL;
    char ns = (lat_e6 < 0) ? 'S' : 'N';
    char ew = (lon_e6 < 0) ? 'W' : 'E';
    uint32_t alat = (lat_e6 < 0) ? (uint32_t)(-lat_e6) : (uint32_t)lat_e6;
    uint32_t alon = (lon_e6 < 0) ? (uint32_t)(-lon_e6) : (uint32_t)lon_e6;
    uint32_t lat_d = alat / 1000000UL;
    uint64_t lat_me6 = (uint64_t)(alat % 1000000UL) * 60ULL;
    uint32_t lat_mi = (uint32_t)(lat_me6 / 1000000ULL);
    uint32_t lat_mf = (uint32_t)((lat_me6 % 1000000ULL) / 10ULL);
    uint32_t lon_d = alon / 1000000UL;
    uint64_t lon_me6 = (uint64_t)(alon % 1000000UL) * 60ULL;
    uint32_t lon_mi = (uint32_t)(lon_me6 / 1000000ULL);
    uint32_t lon_mf = (uint32_t)((lon_me6 % 1000000ULL) / 10ULL);
    uint8_t cs = 0U;
    size_t i;
    size_t len;

    if (status == 'V') {
        snprintf(dst, sz, "$GPRMC,%02lu%02lu%02lu.00,V,,,,,,,161226,,,N",
                 (unsigned long)hh, (unsigned long)mm, (unsigned long)ss);
    } else {
        snprintf(dst, sz, "$GPRMC,%02lu%02lu%02lu.00,A,%02lu%02lu.%05lu,%c,%03lu%02lu.%05lu,%c,0.0,0.0,161226,,,A",
                 (unsigned long)hh, (unsigned long)mm, (unsigned long)ss,
                 (unsigned long)lat_d, (unsigned long)lat_mi, (unsigned long)lat_mf, ns,
                 (unsigned long)lon_d, (unsigned long)lon_mi, (unsigned long)lon_mf, ew);
    }
    len = strlen(dst);
    for (i = 1U; i < len; i++) {
        cs ^= (uint8_t)dst[i];
    }
    if (bad_cs) {
        cs ^= 0xFFU;
    }
    snprintf(dst + len, sz - len, "*%02X\r\n", (unsigned int)cs);
}

//Proses satu kalimat
static void process_sentence(GpsParserState *ps, GpsFilterState *fs, const GeofencePoly *poly, AlertFsmState *fsm, const char *nmea, FILE *csv_fp) {
    GpsRaw raw;
    GpsFiltered filt;
    TrackerStatus status;
    char row_buf[LOGGER_BUF_SIZE];
    uint8_t fresh = 0U;
    uint8_t inside = 0U;
    uint8_t usable;
    size_t i;
    size_t len = strlen(nmea);

    memset(&raw, 0, sizeof(raw));
    for (i = 0U; i < len; i++) {
        gps_parser_feed_char(ps, nmea[i], &raw, &fresh);
        if (fresh) {
            gps_filter_update(fs, &raw, &filt);
            usable = (uint8_t)(filt.fix_valid && filt.has_position && !filt.jump_rejected && poly->count >= 3U);
            if (usable) {
                geofence_check_point(poly, filt.lat_e6, filt.lon_e6, &inside);
            }
            alert_fsm_update(fsm, usable, inside, &status);
            logger_format_row(&raw, &filt, &status, row_buf, sizeof(row_buf));
            if (csv_fp != 0) {
                fputs(row_buf, csv_fp);
            }
        }
    }
}

//Uji stasioner
static void run_test_stationary(const GeofencePoly *poly) {
    static const int32_t jlat[20] = { 0, 28, -24, 30, -26, 20, -18, 25, -22, 16, -28, 24, -15, 29, -20, 18, -25, 22, -19, 12 };
    static const int32_t jlon[20] = { 0, -22, 26, -20, 28, -24, 18, -16, 22, -18, 25, -21, 17, -27, 23, -19, 24, -20, 15, -14 };
    const char *csv_path = "data/synthetic/test1_stationary.csv";
    const char *rep_path = "data/output/test1_report.txt";
    const char *svg_path = "data/output/test1_plot.svg";
    GpsParserState ps;
    GpsFilterState fs;
    AlertFsmState fsm;
    FILE *fp;
    char buf[LOGGER_BUF_SIZE];
    char nmea[128];
    AnalysisSummary sum;
    uint8_t ok = 0U;
    uint32_t i;

    gps_parser_init(&ps);
    gps_filter_init(&fs);
    alert_fsm_init(&fsm);

    fp = fopen(csv_path, "w");
    check_ok(fp != 0, "t1_open_csv");
    if (fp == 0) {
        return;
    }
    logger_format_header(buf, sizeof(buf));
    check_ok(strlen(buf) > 20U && strlen(buf) < LOGGER_BUF_SIZE, "t1_header_size");
    fputs(buf, fp);

    for (i = 0UL; i < 20UL; i++) {
        build_rmc(nmea, sizeof(nmea), 43200UL + i, 'A', -6891480L + jlat[i], 107610659L + jlon[i], 0U);
        process_sentence(&ps, &fs, poly, &fsm, nmea, fp);
    }
    fclose(fp);

    pc_analyze_csv(csv_path, &sum, &ok);
    check_ok(ok == 1U, "t1_analyze_ok");
    check_ok(sum.total_rows == 20UL && sum.valid_fix_rows == 20UL, "t1_row_counts");
    check_ok(sum.inside_alarm_onset_count == 0UL && sum.recovery_alarm_rows == 0UL, "t1_no_false_warn");
    check_ok(sum.filt_rms_m < sum.raw_rms_m, "t1_rms_reduced");

    pc_write_report_txt(rep_path, &sum, &ok);
    check_ok(ok == 1U, "t1_report_ok");
    pc_generate_svg(csv_path, poly->vertices, poly->count, svg_path, &ok);
    check_ok(ok == 1U, "t1_svg_ok");
}

//Uji lintas batas
static void run_test_boundary_walk(const GeofencePoly *poly) {
    const char *csv_path = "data/synthetic/test2_boundary_walk.csv";
    const char *rep_path = "data/output/test2_report.txt";
    const char *svg_path = "data/output/test2_plot.svg";
    GpsParserState ps;
    GpsFilterState fs;
    AlertFsmState fsm;
    FILE *fp;
    char buf[LOGGER_BUF_SIZE];
    char nmea[128];
    AnalysisSummary sum;
    uint8_t ok = 0U;
    int32_t lat = -6892600L;
    uint32_t t = 43300UL;
    uint32_t i;

    gps_parser_init(&ps);
    gps_filter_init(&fs);
    alert_fsm_init(&fsm);

    fp = fopen(csv_path, "w");
    check_ok(fp != 0, "t2_open_csv");
    if (fp == 0) {
        return;
    }
    logger_format_header(buf, sizeof(buf));
    fputs(buf, fp);

    for (i = 0UL; i < 20UL; i++) {
        build_rmc(nmea, sizeof(nmea), t++, 'A', lat, 107610500L, 0U);
        process_sentence(&ps, &fs, poly, &fsm, nmea, fp);
        lat -= 50L;
    }
    for (i = 0UL; i < 22UL; i++) {
        lat += 60L;
        build_rmc(nmea, sizeof(nmea), t++, 'A', lat, 107610500L, 0U);
        process_sentence(&ps, &fs, poly, &fsm, nmea, fp);
    }
    check_ok(fsm.current_state == TRACKER_STATE_SAFE && fsm.inside_streak == 3U, "t2_recovered_safe");
    fclose(fp);

    pc_analyze_csv(csv_path, &sum, &ok);
    check_ok(ok == 1U, "t2_analyze_ok");
    check_ok(sum.outside_rows > 0UL && sum.inside_rows > 0UL, "t2_inside_outside");
    check_ok(sum.warning_rows > 0UL && sum.emergency_rows > 0UL, "t2_warn_emerg");
    check_ok(sum.has_warn_latency == 1U && sum.has_emerg_latency == 1U, "t2_latencies");

    check_ok(sum.warn_latency_sec == 2U && sum.emerg_latency_sec == 5U, "t2_exact_latencies");
    check_ok(sum.recovery_event_count == 1U && sum.recovery_alarm_rows == 2U, "t2_recovery_metrics");
    check_ok(sum.inside_alarm_onset_count == 0U && sum.inside_alarm_overrun_rows == 0U, "t2_no_unexpected_inside_alarm");
    pc_write_report_txt(rep_path, &sum, &ok);
    check_ok(ok == 1U, "t2_report_ok");
    pc_generate_svg(csv_path, poly->vertices, poly->count, svg_path, &ok);
    check_ok(ok == 1U, "t2_svg_ok");
}

//Uji data rusak
static void run_test_faults(const GeofencePoly *poly) {
    const char *csv_path = "data/synthetic/test3_faults.csv";
    const char *rep_path = "data/output/test3_report.txt";
    const char *svg_path = "data/output/test3_plot.svg";
    GpsParserState ps;
    GpsFilterState fs;
    AlertFsmState fsm;
    FILE *fp;
    char buf[LOGGER_BUF_SIZE];
    char nmea[128];
    AnalysisSummary sum;
    uint8_t ok = 0U;

    gps_parser_init(&ps);
    gps_filter_init(&fs);
    alert_fsm_init(&fsm);

    fp = fopen(csv_path, "w");
    check_ok(fp != 0, "t3_open_csv");
    if (fp == 0) {
        return;
    }
    logger_format_header(buf, sizeof(buf));
    fputs(buf, fp);

    build_rmc(nmea, sizeof(nmea), 43400UL, 'A', -6891480L, 107610659L, 0U);
    process_sentence(&ps, &fs, poly, &fsm, nmea, fp);

    build_rmc(nmea, sizeof(nmea), 43401UL, 'A', -6891470L, 107610665L, 0U);
    process_sentence(&ps, &fs, poly, &fsm, nmea, fp);

    build_rmc(nmea, sizeof(nmea), 43402UL, 'A', -6891465L, 107610668L, 1U);
    process_sentence(&ps, &fs, poly, &fsm, nmea, fp);

    build_rmc(nmea, sizeof(nmea), 43403UL, 'A', -6886980L, 107610659L, 0U);
    process_sentence(&ps, &fs, poly, &fsm, nmea, fp);

    build_rmc(nmea, sizeof(nmea), 43404UL, 'A', -6891465L, 107610670L, 0U);
    process_sentence(&ps, &fs, poly, &fsm, nmea, fp);

    build_rmc(nmea, sizeof(nmea), 43408UL, 'V', 0L, 0L, 0U);
    process_sentence(&ps, &fs, poly, &fsm, nmea, fp);

    build_rmc(nmea, sizeof(nmea), 43414UL, 'V', 0L, 0L, 0U);
    process_sentence(&ps, &fs, poly, &fsm, nmea, fp);

    build_rmc(nmea, sizeof(nmea), 43419UL, 'A', -6890925L, 107610670L, 0U);
    process_sentence(&ps, &fs, poly, &fsm, nmea, fp);

    fclose(fp);

    pc_analyze_csv(csv_path, &sum, &ok);
    check_ok(ok == 1U, "t3_analyze_ok");
    check_ok(sum.nofix_rows == 3UL, "t3_nofix_rows");
    check_ok(sum.jump_rows == 1UL, "t3_jump_rows");
    check_ok(sum.unknown_rows == 4U && sum.outside_rows == 0U && sum.inside_rows == 4U, "t3_unknown_not_outside");
    check_ok(sum.max_gap_sec >= 15UL, "t3_gap_15s");

    pc_write_report_txt(rep_path, &sum, &ok);
    check_ok(ok == 1U, "t3_report_ok");
    pc_generate_svg(csv_path, poly->vertices, poly->count, svg_path, &ok);
    check_ok(ok == 1U, "t3_svg_ok");
}

//Uji statistik transisi dari CSV terkontrol (terpisah dari pipeline NMEA).
static void emit_sample(FILE *fp, uint32_t t, uint8_t fix, uint8_t jump,
                        uint8_t inside, uint8_t state) {
    fprintf(fp, "%lu,-6891480,107610659,-6891480,107610659,%u,%u,%u,%u,%u,%u,1,0\n",
        (unsigned long)t, (unsigned)fix, (unsigned)inside, (unsigned)state,
        (unsigned)(state != TRACKER_STATE_SAFE),
        (unsigned)(state == TRACKER_STATE_EMERGENCY), (unsigned)jump);
}

static void run_test_analyzer_regression(void) {
    const char *path = "data/synthetic/test4_analyzer_regression.csv";
    FILE *fp = fopen(path, "w");
    AnalysisSummary sum;
    uint8_t ok = 0U;
    char header[LOGGER_BUF_SIZE];
    check_ok(fp != 0, "t4_open_csv");
    if (!fp) return;
    logger_format_header(header, sizeof(header));
    fputs(header, fp);
    // First row already WARNING: no inferred warning transition.
    emit_sample(fp, 86390U, 1, 0, 0, 1);
    emit_sample(fp, 86391U, 1, 0, 1, 1);
    emit_sample(fp, 86392U, 1, 0, 1, 1);
    emit_sample(fp, 86393U, 1, 0, 1, 0);
    // First new outside streak broken by no-fix, then crosses midnight.
    emit_sample(fp, 86394U, 1, 0, 0, 0);
    emit_sample(fp, 86395U, 0, 0, 0, 0);
    emit_sample(fp, 86396U, 1, 0, 0, 0);
    emit_sample(fp, 86397U, 1, 0, 0, 0);
    emit_sample(fp, 86398U, 1, 0, 0, 1);
    emit_sample(fp, 86399U, 1, 0, 0, 1);
    emit_sample(fp, 0U, 1, 0, 0, 1);
    emit_sample(fp, 1U, 1, 0, 0, 2);
    // Invalid observations retain active alarm, but reset the recovery streak.
    emit_sample(fp, 2U, 1, 0, 1, 2);
    emit_sample(fp, 3U, 1, 1, 0, 2);
    emit_sample(fp, 4U, 1, 0, 1, 2);
    emit_sample(fp, 5U, 1, 0, 1, 2);
    emit_sample(fp, 6U, 1, 0, 1, 0);
    // Second event with jump interruption before warning, then no-fix after warning.
    emit_sample(fp, 7U, 1, 0, 0, 0);
    emit_sample(fp, 8U, 1, 1, 0, 0);
    emit_sample(fp, 9U, 1, 0, 0, 0);
    emit_sample(fp, 10U, 1, 0, 0, 0);
    emit_sample(fp, 11U, 1, 0, 0, 1);
    emit_sample(fp, 12U, 0, 0, 0, 1);
    emit_sample(fp, 13U, 1, 0, 0, 1);
    emit_sample(fp, 14U, 1, 0, 0, 1);
    emit_sample(fp, 15U, 1, 0, 0, 1);
    emit_sample(fp, 16U, 1, 0, 0, 1);
    emit_sample(fp, 17U, 1, 0, 0, 1);
    emit_sample(fp, 18U, 1, 0, 0, 2);
    emit_sample(fp, 19U, 1, 0, 1, 2);
    emit_sample(fp, 20U, 1, 0, 1, 2);
    emit_sample(fp, 21U, 1, 0, 1, 0);
    fclose(fp);
    pc_analyze_csv(path, &sum, &ok);
    check_ok(ok == 1U, "t4_analyze_ok");
    check_ok(sum.total_rows == 32U, "t4_row_count");
    check_ok(sum.unknown_rows == 4U && sum.jump_rows == 2U && sum.nofix_rows == 2U, "t4_unknown_counts");
    check_ok(sum.inside_rows + sum.outside_rows + sum.unknown_rows == sum.total_rows, "t4_classification_partition");
    check_ok(sum.warn_event_count == 2U && sum.emerg_event_count == 2U && sum.recovery_event_count == 3U, "t4_transition_counts");
    check_ok(sum.warn_latency_count == 2U && sum.warn_latency_min_sec == 2U && sum.warn_latency_max_sec == 2U && sum.warn_latency_mean_sec == 2.0, "t4_warn_latency_restarted");
    check_ok(sum.emerg_latency_count == 2U && sum.emerg_latency_min_sec == 5U && sum.emerg_latency_max_sec == 5U && sum.emerg_latency_mean_sec == 5.0, "t4_emerg_latency_midnight_and_reset");
    check_ok(sum.recovery_alarm_rows == 7U && sum.inside_alarm_onset_count == 0U && sum.inside_alarm_overrun_rows == 0U, "t4_recovery_rows");
    pc_write_report_txt("data/output/test4_report.txt", &sum, &ok);
    check_ok(ok == 1U, "t4_report_ok");
    // Separate anomalous log: onset while inside, followed by overrun.
    path = "data/synthetic/test5_analyzer_anomaly.csv";
    fp = fopen(path, "w");
    check_ok(fp != 0, "t5_open_csv");
    if (!fp) return;
    fputs(header, fp);
    emit_sample(fp, 100U, 1, 0, 1, 0);
    emit_sample(fp, 101U, 1, 0, 1, 1);
    emit_sample(fp, 102U, 1, 0, 1, 1);
    emit_sample(fp, 103U, 1, 0, 1, 1);
    // Invalid numeric fields must not enter the statistics.
    fputs("104,0,0,0,0,256,1,0,0,0,0,1,0\n", fp);
    fputs("105,0,0,0,0,1,1,0,0,0,0,1,0,99\n", fp);
    fputs("106,0,0,0,0,1,1,0,0,0,0,1,999999999999999999999999\n", fp);
    fclose(fp);
    pc_analyze_csv(path, &sum, &ok);
    check_ok(ok && sum.total_rows == 4U && sum.malformed_rows == 3U, "t5_malformed_rows_excluded");
    check_ok(sum.inside_alarm_onset_count == 1U && sum.inside_alarm_overrun_rows == 2U, "t5_inside_anomaly_detected");
    check_ok(sum.warn_event_count == 1U && !sum.has_warn_latency, "t5_no_outside_latency_for_inside_onset");
    pc_write_report_txt("data/output/test5_report.txt", &sum, &ok);
    check_ok(ok == 1U, "t5_report_ok");
}

int main(void) {
    GeofencePoly poly;
    geofence_init_ganesha(&poly);
    check_ok(poly.count == 22U, "init_ganesha_22_vertices");

    run_test_stationary(&poly);
    run_test_boundary_walk(&poly);
    run_test_faults(&poly);
    run_test_analyzer_regression();

    printf("Checks: %lu, Failed: %lu\n", (unsigned long)g_checks, (unsigned long)g_failed);
    if (g_failed == 0U) {
        printf("ALL LOGGER & PC TESTS PASSED\n");
        return 0;
    }
    return 1;
}
