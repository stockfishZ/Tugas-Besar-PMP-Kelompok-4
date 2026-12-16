//Thoriq Al Maududi 13224054
//Analisis log PC
#ifndef PC_ANALYZER_H
#define PC_ANALYZER_H

#include <stdint.h>
#include "../../arduino/src/common/types.h"

#define PC_MAX_POLY_VERTICES 64U

typedef struct {
    uint32_t total_rows;
    uint32_t malformed_rows;
    uint32_t valid_fix_rows;
    uint32_t nofix_rows;
    uint32_t jump_rows;
    uint32_t inside_rows;
    uint32_t outside_rows;
    uint32_t warning_rows;
    uint32_t emergency_rows;
    uint32_t unknown_rows;
    uint32_t recovery_alarm_rows;
    uint32_t inside_alarm_onset_count;
    uint32_t inside_alarm_overrun_rows;
    uint32_t warn_event_count;
    uint32_t emerg_event_count;
    uint32_t recovery_event_count;
    uint32_t warn_latency_count;
    uint32_t emerg_latency_count;
    uint32_t warn_latency_min_sec, warn_latency_max_sec;
    uint32_t emerg_latency_min_sec, emerg_latency_max_sec;
    double warn_latency_mean_sec, emerg_latency_mean_sec;
    double raw_rms_m;
    double filt_rms_m;
    double raw_max_dev_m;
    double filt_max_dev_m;
    uint32_t warn_latency_sec;
    uint32_t emerg_latency_sec;
    uint8_t has_warn_latency;
    uint8_t has_emerg_latency;
    uint32_t max_gap_sec;
} AnalysisSummary;

void pc_load_polygon_csv(const char *path, GeoPoint *pts, uint16_t max_pts, uint16_t *out_count);
void pc_analyze_csv(const char *csv_path, AnalysisSummary *summary, uint8_t *ok);
void pc_write_report_txt(const char *out_path, const AnalysisSummary *summary, uint8_t *ok);
void pc_generate_svg(const char *csv_path, const GeoPoint *poly, uint16_t poly_count, const char *svg_path, uint8_t *ok);

#endif
