//Geofence poligon
#ifndef GEOFENCE_H
#define GEOFENCE_H

#include <stdint.h>
#include "../common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GEOFENCE_MAX_VERTICES 24U

typedef struct {
    const GeoPoint *vertices;
    uint8_t count;
} GeofencePoly;

void geofence_init_ganesha(GeofencePoly *poly);
void geofence_check_point(const GeofencePoly *poly, int32_t lat_e6, int32_t lon_e6, uint8_t *is_inside);

#ifdef __cplusplus
}
#endif

#endif
