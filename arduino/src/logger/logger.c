//Thoriq Al Maududi 13224054
//Format log CSV
#include "logger.h"

//Tambah satu karakter
static void append_char(char *buf, uint16_t buf_size, uint16_t *pos, char c) {
    if (*pos + 1U < buf_size) {
        buf[*pos] = c;
        (*pos)++;
    }
}

//Tambah string
static void append_str(char *buf, uint16_t buf_size, uint16_t *pos, const char *s) {
    uint16_t i = 0U;
    if (s == 0) {
        return;
    }
    while (s[i] != '\0') {
        append_char(buf, buf_size, pos, s[i]);
        i++;
    }
}

//Tambah angka unsigned
static void append_u32(char *buf, uint16_t buf_size, uint16_t *pos, uint32_t val) {
    char tmp[12];
    uint8_t n = 0U;
    if (val == 0UL) {
        append_char(buf, buf_size, pos, '0');
        return;
    }
    while (val > 0UL) {
        tmp[n++] = (char)('0' + (val % 10UL));
        val /= 10UL;
    }
    while (n > 0U) {
        n--;
        append_char(buf, buf_size, pos, tmp[n]);
    }
}

//Tambah angka signed
static void append_i32(char *buf, uint16_t buf_size, uint16_t *pos, int32_t val) {
    uint32_t mag;
    if (val < 0L) {
        append_char(buf, buf_size, pos, '-');
        mag = 0UL - (uint32_t)val;
    } else {
        mag = (uint32_t)val;
    }
    append_u32(buf, buf_size, pos, mag);
}

//Header CSV
void logger_format_header(char *buf, uint16_t buf_size) {
    uint16_t pos = 0U;
    if (buf == 0 || buf_size == 0U) {
        return;
    }
    append_str(buf, buf_size, &pos, "time_sec,raw_lat_e6,raw_lon_e6,filt_lat_e6,filt_lon_e6,fix,geofence,state,warn,emerg,jump,gap,speed\n");
    buf[pos] = '\0';
}

//Baris CSV
void logger_format_row(const GpsRaw *raw, const GpsFiltered *filt, const TrackerStatus *status, char *buf, uint16_t buf_size) {
    uint16_t pos = 0U;
    uint32_t t_sec;
    int32_t rlat;
    int32_t rlon;
    int32_t flat;
    int32_t flon;
    uint8_t fix_v;
    uint8_t geo_v;
    uint8_t st_v;
    uint8_t warn_v;
    uint8_t emerg_v;
    uint8_t jump_v;
    uint32_t gap_v;
    uint16_t spd_v;

    if (buf == 0 || buf_size == 0U) {
        return;
    }

    t_sec = (filt != 0) ? filt->time_sec : ((raw != 0) ? raw->time_sec : 0UL);
    rlat = (raw != 0) ? raw->lat_e6 : 0L;
    rlon = (raw != 0) ? raw->lon_e6 : 0L;
    flat = (filt != 0) ? filt->lat_e6 : 0L;
    flon = (filt != 0) ? filt->lon_e6 : 0L;
    fix_v = (filt != 0) ? filt->fix_valid : 0U;
    geo_v = (status != 0) ? status->inside_geofence : 0U;
    st_v = (status != 0) ? status->state : 0U;
    warn_v = (status != 0) ? status->warning_flag : 0U;
    emerg_v = (status != 0) ? status->emergency_trigger : 0U;
    jump_v = (filt != 0) ? filt->jump_rejected : 0U;
    gap_v = (filt != 0) ? filt->gap_sec : 0UL;
    spd_v = (filt != 0) ? filt->implied_speed_cmps : 0U;

    append_u32(buf, buf_size, &pos, t_sec);
    append_char(buf, buf_size, &pos, ',');
    append_i32(buf, buf_size, &pos, rlat);
    append_char(buf, buf_size, &pos, ',');
    append_i32(buf, buf_size, &pos, rlon);
    append_char(buf, buf_size, &pos, ',');
    append_i32(buf, buf_size, &pos, flat);
    append_char(buf, buf_size, &pos, ',');
    append_i32(buf, buf_size, &pos, flon);
    append_char(buf, buf_size, &pos, ',');
    append_u32(buf, buf_size, &pos, (uint32_t)fix_v);
    append_char(buf, buf_size, &pos, ',');
    append_u32(buf, buf_size, &pos, (uint32_t)geo_v);
    append_char(buf, buf_size, &pos, ',');
    append_u32(buf, buf_size, &pos, (uint32_t)st_v);
    append_char(buf, buf_size, &pos, ',');
    append_u32(buf, buf_size, &pos, (uint32_t)warn_v);
    append_char(buf, buf_size, &pos, ',');
    append_u32(buf, buf_size, &pos, (uint32_t)emerg_v);
    append_char(buf, buf_size, &pos, ',');
    append_u32(buf, buf_size, &pos, (uint32_t)jump_v);
    append_char(buf, buf_size, &pos, ',');
    append_u32(buf, buf_size, &pos, gap_v);
    append_char(buf, buf_size, &pos, ',');
    append_u32(buf, buf_size, &pos, (uint32_t)spd_v);
    append_char(buf, buf_size, &pos, '\n');
    buf[pos] = '\0';
}
