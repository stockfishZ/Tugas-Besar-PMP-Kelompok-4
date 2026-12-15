//Rafa Satria Pratama 13224074
//Filter GPS
#ifndef GPS_FILTER_H
#define GPS_FILTER_H

#include <stdint.h>
#include "../common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GPS_MAX_SPEED_CMPS 1200U
#define GPS_JUMP_REANCHOR_COUNT 3U
#define GPS_EMA_NUM 3
#define GPS_EMA_DEN 10
#define GPS_GAP_REANCHOR_SEC 5UL

typedef struct {
    uint8_t initialized;
    int32_t filt_lat_e6;
    int32_t filt_lon_e6;
    int32_t last_valid_lat_e6;
    int32_t last_valid_lon_e6;
    uint32_t last_valid_time_sec;
    uint8_t consecutive_jumps;
    uint32_t total_jumps_rejected;
    uint32_t total_nofix;
} GpsFilterState;

void gps_filter_init(GpsFilterState *st);
void gps_filter_distance_cm(int32_t lat1_e6, int32_t lon1_e6, int32_t lat2_e6, int32_t lon2_e6, uint32_t *out_dist_cm);
void gps_filter_update(GpsFilterState *st, const GpsRaw *raw, GpsFiltered *out);

#ifdef __cplusplus
}
#endif

#endif
