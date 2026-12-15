//Rafa Satria Pratama 13224074
#include "gps_filter.h"
#include <string.h>

//Akar integer
static void isqrt_u64(uint64_t val, uint32_t *out) {
    uint64_t res = 0ULL;
    uint64_t bit = (uint64_t)1ULL << 62;
    while (bit > val) {
        bit >>= 2;
    }
    while (bit != 0ULL) {
        if (val >= res + bit) {
            val -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    if (res > 0xFFFFFFFFULL) {
        *out = 0xFFFFFFFFUL;
    } else {
        *out = (uint32_t)res;
    }
}

void gps_filter_init(GpsFilterState *st) {
    if (st == 0) {
        return;
    }
    memset(st, 0, sizeof(*st));
}

//Hitung jarak
void gps_filter_distance_cm(int32_t lat1_e6, int32_t lon1_e6, int32_t lat2_e6, int32_t lon2_e6, uint32_t *out_dist_cm) {
    int64_t dlat;
    int64_t dlon;
    int64_t dy_cm;
    int64_t dx_cm;
    uint64_t ady;
    uint64_t adx;
    uint64_t sq;

    if (out_dist_cm == 0) {
        return;
    }
    dlat = (int64_t)lat2_e6 - (int64_t)lat1_e6;
    dlon = (int64_t)lon2_e6 - (int64_t)lon1_e6;
    dy_cm = (dlat * 111132LL) / 10000LL;
    dx_cm = (dlon * 110516LL) / 10000LL;
    ady = (dy_cm < 0LL) ? (uint64_t)(-dy_cm) : (uint64_t)dy_cm;
    adx = (dx_cm < 0LL) ? (uint64_t)(-dx_cm) : (uint64_t)dx_cm;
    if (ady > 2000000000ULL || adx > 2000000000ULL) {
        *out_dist_cm = 0xFFFFFFFFUL;
        return;
    }
    sq = adx * adx + ady * ady;
    isqrt_u64(sq, out_dist_cm);
}

//Update filter GPS
void gps_filter_update(GpsFilterState *st, const GpsRaw *raw, GpsFiltered *out) {
    uint32_t dt;
    uint32_t dt_eff;
    uint32_t dist_cm = 0UL;
    uint32_t raw_speed;
    uint16_t speed_cmps;
    int64_t diff_lat;
    int64_t diff_lon;

    if (out == 0) {
        return;
    }
    memset(out, 0, sizeof(*out));
    if (st == 0 || raw == 0) {
        return;
    }

    if (!raw->checksum_ok || !raw->sentence_ok || !raw->fix_valid) {
        st->total_nofix++;
        out->lat_e6 = st->filt_lat_e6;
        out->lon_e6 = st->filt_lon_e6;
        out->has_position = st->initialized;
        out->fix_valid = 0U;
        out->time_sec = raw->sentence_ok ? raw->time_sec : st->last_valid_time_sec;
        return;
    }

    if (!st->initialized) {
        st->filt_lat_e6 = raw->lat_e6;
        st->filt_lon_e6 = raw->lon_e6;
        st->last_valid_lat_e6 = raw->lat_e6;
        st->last_valid_lon_e6 = raw->lon_e6;
        st->last_valid_time_sec = raw->time_sec;
        st->initialized = 1U;
        st->consecutive_jumps = 0U;

        out->time_sec = raw->time_sec;
        out->lat_e6 = st->filt_lat_e6;
        out->lon_e6 = st->filt_lon_e6;
        out->fix_valid = 1U;
        out->has_position = 1U;
        out->gap_sec = 0UL;
        out->implied_speed_cmps = 0U;
        return;
    }

    if (raw->time_sec >= st->last_valid_time_sec) {
        dt = raw->time_sec - st->last_valid_time_sec;
    } else {
        dt = (86400UL - st->last_valid_time_sec) + raw->time_sec;
    }
    dt_eff = (dt == 0UL) ? 1UL : dt;

    gps_filter_distance_cm(st->last_valid_lat_e6, st->last_valid_lon_e6, raw->lat_e6, raw->lon_e6, &dist_cm);
    raw_speed = dist_cm / dt_eff;
    speed_cmps = (raw_speed > 65535UL) ? 65535U : (uint16_t)raw_speed;

    if (raw_speed > (uint32_t)GPS_MAX_SPEED_CMPS) {
        st->consecutive_jumps++;
        if (st->consecutive_jumps < GPS_JUMP_REANCHOR_COUNT) {
            st->total_jumps_rejected++;
            out->time_sec = raw->time_sec;
            out->lat_e6 = st->filt_lat_e6;
            out->lon_e6 = st->filt_lon_e6;
            out->fix_valid = 1U;
            out->has_position = 1U;
            out->jump_rejected = 1U;
            out->gap_sec = dt;
            out->implied_speed_cmps = speed_cmps;
            return;
        }
        st->filt_lat_e6 = raw->lat_e6;
        st->filt_lon_e6 = raw->lon_e6;
        st->consecutive_jumps = 0U;
        out->reanchored = 1U;
    } else {
        st->consecutive_jumps = 0U;
        if (dt >= GPS_GAP_REANCHOR_SEC) {
            st->filt_lat_e6 = raw->lat_e6;
            st->filt_lon_e6 = raw->lon_e6;
            out->reanchored = 1U;
        } else {
            diff_lat = (int64_t)raw->lat_e6 - (int64_t)st->filt_lat_e6;
            diff_lon = (int64_t)raw->lon_e6 - (int64_t)st->filt_lon_e6;
            st->filt_lat_e6 += (int32_t)((diff_lat * (int64_t)GPS_EMA_NUM) / (int64_t)GPS_EMA_DEN);
            st->filt_lon_e6 += (int32_t)((diff_lon * (int64_t)GPS_EMA_NUM) / (int64_t)GPS_EMA_DEN);
        }
    }

    st->last_valid_lat_e6 = raw->lat_e6;
    st->last_valid_lon_e6 = raw->lon_e6;
    st->last_valid_time_sec = raw->time_sec;

    out->time_sec = raw->time_sec;
    out->lat_e6 = st->filt_lat_e6;
    out->lon_e6 = st->filt_lon_e6;
    out->fix_valid = 1U;
    out->has_position = 1U;
    out->gap_sec = dt;
    out->implied_speed_cmps = speed_cmps;
}
