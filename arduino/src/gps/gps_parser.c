//Rafa Satria Pratama 13224074
#include "gps_parser.h"
#include <string.h>

//Konversi hex
static void hex_nibble(char c, uint8_t *val, uint8_t *ok) {
    if (c >= '0' && c <= '9') {
        *val = (uint8_t)(c - '0');
        *ok = 1U;
    } else if (c >= 'A' && c <= 'F') {
        *val = (uint8_t)(c - 'A' + 10);
        *ok = 1U;
    } else if (c >= 'a' && c <= 'f') {
        *val = (uint8_t)(c - 'a' + 10);
        *ok = 1U;
    } else {
        *val = 0U;
        *ok = 0U;
    }
}

static void hex_byte(char hi, char lo, uint8_t *val, uint8_t *ok) {
    uint8_t h = 0U;
    uint8_t l = 0U;
    uint8_t ok_h = 0U;
    uint8_t ok_l = 0U;
    hex_nibble(hi, &h, &ok_h);
    hex_nibble(lo, &l, &ok_l);
    if (ok_h && ok_l) {
        *val = (uint8_t)((h << 4) | l);
        *ok = 1U;
    } else {
        *val = 0U;
        *ok = 0U;
    }
}

//Ambil field
static void find_field_bounds(const char *line, uint16_t start, uint16_t limit, uint16_t *field_len, uint16_t *next_start, uint8_t *found_sep) {
    uint16_t pos = start;
    while (pos < limit && line[pos] != ',') {
        pos++;
    }
    *field_len = pos - start;
    if (pos < limit && line[pos] == ',') {
        *next_start = pos + 1U;
        *found_sep = 1U;
    } else {
        *next_start = pos;
        *found_sep = 0U;
    }
}

//Parsing waktu UTC
static void parse_utc_time(const char *s, uint16_t len, uint32_t *time_sec, uint8_t *ok) {
    uint32_t hh;
    uint32_t mm;
    uint32_t ss;
    uint8_t i;
    *ok = 0U;
    *time_sec = 0UL;
    if (len < 6U) {
        return;
    }
    for (i = 0U; i < 6U; i++) {
        if (s[i] < '0' || s[i] > '9') {
            return;
        }
    }
    hh = (uint32_t)(s[0] - '0') * 10UL + (uint32_t)(s[1] - '0');
    mm = (uint32_t)(s[2] - '0') * 10UL + (uint32_t)(s[3] - '0');
    ss = (uint32_t)(s[4] - '0') * 10UL + (uint32_t)(s[5] - '0');
    if (hh >= 24UL || mm >= 60UL || ss >= 60UL) {
        return;
    }
    *time_sec = hh * 3600UL + mm * 60UL + ss;
    *ok = 1U;
}

//Parsing koordinat
static void parse_nmea_coord(const char *s, uint16_t len, uint8_t deg_digits, int32_t *out_e6, uint8_t *ok) {
    uint16_t idx = 0U;
    uint32_t deg = 0UL;
    uint32_t min_int = 0UL;
    uint32_t frac_6 = 0UL;
    uint32_t scale = 100000UL;
    int64_t total_min_e6;
    int64_t deg_e6;
    uint8_t i;

    *ok = 0U;
    *out_e6 = 0L;
    if (len < (uint16_t)(deg_digits + 2U)) {
        return;
    }
    for (i = 0U; i < deg_digits; i++) {
        if (s[idx] < '0' || s[idx] > '9') {
            return;
        }
        deg = deg * 10UL + (uint32_t)(s[idx] - '0');
        idx++;
    }
    for (i = 0U; i < 2U; i++) {
        if (s[idx] < '0' || s[idx] > '9') {
            return;
        }
        min_int = min_int * 10UL + (uint32_t)(s[idx] - '0');
        idx++;
    }
    if (min_int >= 60UL) {
        return;
    }
    if (idx < len) {
        if (s[idx] != '.') {
            return;
        }
        idx++;
        while (idx < len) {
            if (s[idx] < '0' || s[idx] > '9') {
                return;
            }
            if (scale >= 1UL) {
                frac_6 += (uint32_t)(s[idx] - '0') * scale;
                scale /= 10UL;
            }
            idx++;
        }
    }
    total_min_e6 = (int64_t)min_int * 1000000LL + (int64_t)frac_6;
    deg_e6 = (int64_t)deg * 1000000LL + (total_min_e6 + 30LL) / 60LL;
    *out_e6 = (int32_t)deg_e6;
    *ok = 1U;
}

void gps_parser_init(GpsParserState *st) {
    if (st == 0) {
        return;
    }
    memset(st, 0, sizeof(*st));
}

//Parsing RMC
void gps_parse_rmc_line(const char *line, GpsRaw *out) {
    uint16_t star_idx = 1U;
    uint8_t calc_cs = 0U;
    uint8_t exp_cs = 0U;
    uint8_t hex_ok = 0U;
    uint16_t pos = 7U;
    uint16_t flen = 0U;
    uint16_t next_pos = 0U;
    uint8_t sep = 0U;
    uint8_t ok = 0U;
    int32_t lat_val = 0L;
    int32_t lon_val = 0L;

    if (out == 0) {
        return;
    }
    memset(out, 0, sizeof(*out));
    if (line == 0) {
        return;
    }
    if (strncmp(line, "$GPRMC,", 7) != 0 && strncmp(line, "$GNRMC,", 7) != 0) {
        return;
    }
    //Cek checksum
    while (line[star_idx] != '\0' && line[star_idx] != '*') {
        calc_cs ^= (uint8_t)line[star_idx];
        star_idx++;
    }
    if (line[star_idx] != '*' || line[star_idx + 1U] == '\0' || line[star_idx + 2U] == '\0') {
        return;
    }
    hex_byte(line[star_idx + 1U], line[star_idx + 2U], &exp_cs, &hex_ok);
    if (!hex_ok || calc_cs != exp_cs) {
        return;
    }
    out->checksum_ok = 1U;

    find_field_bounds(line, pos, star_idx, &flen, &next_pos, &sep);
    if (!sep) {
        return;
    }
    parse_utc_time(&line[pos], flen, &out->time_sec, &ok);
    if (!ok) {
        return;
    }
    pos = next_pos;

    find_field_bounds(line, pos, star_idx, &flen, &next_pos, &sep);
    if (!sep || flen != 1U) {
        return;
    }
    if (line[pos] == 'V') {
        out->fix_valid = 0U;
        out->sentence_ok = 1U;
        return;
    }
    if (line[pos] != 'A') {
        return;
    }
    out->fix_valid = 1U;
    pos = next_pos;

    find_field_bounds(line, pos, star_idx, &flen, &next_pos, &sep);
    if (!sep) {
        return;
    }
    parse_nmea_coord(&line[pos], flen, 2U, &lat_val, &ok);
    if (!ok) {
        return;
    }
    pos = next_pos;

    find_field_bounds(line, pos, star_idx, &flen, &next_pos, &sep);
    if (!sep || flen != 1U) {
        return;
    }
    if (line[pos] == 'S') {
        lat_val = -lat_val;
    } else if (line[pos] != 'N') {
        return;
    }
    if (lat_val < -90000000L || lat_val > 90000000L) {
        return;
    }
    pos = next_pos;

    find_field_bounds(line, pos, star_idx, &flen, &next_pos, &sep);
    if (!sep) {
        return;
    }
    parse_nmea_coord(&line[pos], flen, 3U, &lon_val, &ok);
    if (!ok) {
        return;
    }
    pos = next_pos;

    find_field_bounds(line, pos, star_idx, &flen, &next_pos, &sep);
    if (flen != 1U) {
        return;
    }
    if (line[pos] == 'W') {
        lon_val = -lon_val;
    } else if (line[pos] != 'E') {
        return;
    }
    if (lon_val < -180000000L || lon_val > 180000000L) {
        return;
    }

    out->lat_e6 = lat_val;
    out->lon_e6 = lon_val;
    out->sentence_ok = 1U;
}

//Baca karakter serial
void gps_parser_feed_char(GpsParserState *st, char c, GpsRaw *out, uint8_t *has_new_sample) {
    if (has_new_sample != 0) {
        *has_new_sample = 0U;
    }
    if (st == 0 || out == 0 || has_new_sample == 0) {
        return;
    }
    if (c == '$') {
        st->idx = 0U;
        st->in_sentence = 1U;
        st->overflow_flag = 0U;
        st->buf[st->idx++] = c;
        return;
    }
    if (!st->in_sentence) {
        return;
    }
    if (c == '\r' || c == '\n') {
        st->buf[st->idx] = '\0';
        st->in_sentence = 0U;
        if (!st->overflow_flag && st->idx > 6U) {
            if (strncmp(st->buf, "$GPRMC,", 7) == 0 || strncmp(st->buf, "$GNRMC,", 7) == 0) {
                gps_parse_rmc_line(st->buf, out);
                *has_new_sample = 1U;
                if (out->checksum_ok && out->sentence_ok) {
                    st->valid_count++;
                } else {
                    st->corrupt_count++;
                }
            }
        }
        return;
    }
    if (!st->overflow_flag) {
        if (st->idx < (uint8_t)(GPS_LINE_BUF_SIZE - 1U)) {
            st->buf[st->idx++] = c;
        } else {
            st->overflow_flag = 1U;
            st->corrupt_count++;
        }
    }
}
