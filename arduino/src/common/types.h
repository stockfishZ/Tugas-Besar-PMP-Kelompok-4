//Rafa Satria Pratama 13224074
//Tipe data bersama
#ifndef TYPES_H
#define TYPES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TRACKER_STATE_SAFE 0U
#define TRACKER_STATE_WARNING 1U
#define TRACKER_STATE_EMERGENCY 2U

typedef struct {
    uint32_t time_sec;
    int32_t lat_e6;
    int32_t lon_e6;
    uint8_t fix_valid;
    uint8_t checksum_ok;
    uint8_t sentence_ok;
} GpsRaw;

typedef struct {
    uint32_t time_sec;
    int32_t lat_e6;
    int32_t lon_e6;
    uint8_t fix_valid;
    uint8_t has_position;
    uint8_t jump_rejected;
    uint8_t reanchored;
    uint32_t gap_sec;
    uint16_t implied_speed_cmps;
} GpsFiltered;

typedef struct {
    int32_t lat_e6;
    int32_t lon_e6;
} GeoPoint;

typedef struct {
    uint8_t inside_geofence;
    uint8_t state;
    uint8_t warning_flag;
    uint8_t emergency_trigger;
} TrackerStatus;

#ifdef __cplusplus
}
#endif

#endif
