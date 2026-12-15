#include "geofence.h"
#include "campus_boundary.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#endif

void geofence_init_ganesha(GeofencePoly *poly) {
    if (!poly) return;
    poly->vertices = campus_vertices;
    poly->count = CAMPUS_VERTEX_COUNT;
}

/* Only the built-in array lives in AVR flash; caller-supplied polygons are RAM. */
static void read_vertex(const GeofencePoly *poly, uint8_t i, GeoPoint *p) {
#ifdef __AVR__
    if (poly->vertices == campus_vertices) {
        memcpy_P(p, &campus_vertices[i], sizeof(*p));
        return;
    }
#endif
    *p = poly->vertices[i];
}

/* x=longitude, y=latitude. Half-open ray crossing avoids double-counting vertices. */
void geofence_check_point(const GeofencePoly *poly, int32_t lat_e6, int32_t lon_e6, uint8_t *is_inside) {
    GeoPoint a, b;
    uint8_t i, inside = 0U;
    int64_t dx, dy, px, py, cross;
    if (!is_inside) return;
    *is_inside = 0U;
    if (!poly || !poly->vertices || poly->count < 3U || poly->count > GEOFENCE_MAX_VERTICES) return;
    if (lat_e6 < -90000000L || lat_e6 > 90000000L || lon_e6 < -180000000L || lon_e6 > 180000000L) return;
    read_vertex(poly, poly->count - 1U, &a);
    for (i = 0U; i < poly->count; ++i) {
        read_vertex(poly, i, &b);
        if (a.lat_e6 < -90000000L || a.lat_e6 > 90000000L || a.lon_e6 < -180000000L || a.lon_e6 > 180000000L ||
            b.lat_e6 < -90000000L || b.lat_e6 > 90000000L || b.lon_e6 < -180000000L || b.lon_e6 > 180000000L) return;
        dx = (int64_t)b.lon_e6 - a.lon_e6;
        dy = (int64_t)b.lat_e6 - a.lat_e6;
        px = (int64_t)lon_e6 - a.lon_e6;
        py = (int64_t)lat_e6 - a.lat_e6;
        cross = dx * py - dy * px;
        /* Boundary included by policy. Zero-length edges are harmless. */
        if (cross == 0 &&
            lon_e6 >= (a.lon_e6 < b.lon_e6 ? a.lon_e6 : b.lon_e6) &&
            lon_e6 <= (a.lon_e6 > b.lon_e6 ? a.lon_e6 : b.lon_e6) &&
            lat_e6 >= (a.lat_e6 < b.lat_e6 ? a.lat_e6 : b.lat_e6) &&
            lat_e6 <= (a.lat_e6 > b.lat_e6 ? a.lat_e6 : b.lat_e6)) {
            *is_inside = 1U;
            return;
        }
        if ((a.lat_e6 > lat_e6) != (b.lat_e6 > lat_e6)) {
            if ((dy > 0 && cross > 0) || (dy < 0 && cross < 0)) inside ^= 1U;
        }
        a = b;
    }
    *is_inside = inside;
}
