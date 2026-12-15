//Rafa Satria Pratama 13224074
//Uji modul GPS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common/types.h"
#include "gps/gps_parser.h"
#include "gps/gps_filter.h"

static uint32_t g_tests_run = 0U;
static uint32_t g_tests_failed = 0U;

static void check_cond(int cond, const char *label) {
    g_tests_run++;
    if (!cond) {
        g_tests_failed++;
        printf("FAIL: %s\n", label);
    }
}

static void feed_string(GpsParserState *st, const char *s, GpsRaw *out, uint8_t *got_sample) {
    size_t i;
    size_t n = strlen(s);
    uint8_t flag = 0U;
    *got_sample = 0U;
    for (i = 0U; i < n; i++) {
        gps_parser_feed_char(st, s[i], out, &flag);
        if (flag) {
            *got_sample = 1U;
        }
    }
}

static void make_rmc_sentence(char *dst, size_t dst_sz, uint32_t time_sec, char status, int32_t lat_e6, int32_t lon_e6) {
    uint32_t hh = (time_sec / 3600UL) % 24UL;
    uint32_t mm = (time_sec % 3600UL) / 60UL;
    uint32_t ss = time_sec % 60UL;
    char ns = (lat_e6 < 0) ? 'S' : 'N';
    char ew = (lon_e6 < 0) ? 'W' : 'E';
    uint32_t alat = (lat_e6 < 0) ? (uint32_t)(-lat_e6) : (uint32_t)lat_e6;
    uint32_t alon = (lon_e6 < 0) ? (uint32_t)(-lon_e6) : (uint32_t)lon_e6;
    uint32_t lat_d = alat / 1000000UL;
    uint64_t lat_m_e6 = (uint64_t)(alat % 1000000UL) * 60ULL;
    uint32_t lat_m_int = (uint32_t)(lat_m_e6 / 1000000ULL);
    uint32_t lat_m_frac = (uint32_t)((lat_m_e6 % 1000000ULL) / 10ULL);
    uint32_t lon_d = alon / 1000000UL;
    uint64_t lon_m_e6 = (uint64_t)(alon % 1000000UL) * 60ULL;
    uint32_t lon_m_int = (uint32_t)(lon_m_e6 / 1000000ULL);
    uint32_t lon_m_frac = (uint32_t)((lon_m_e6 % 1000000ULL) / 10ULL);
    uint8_t cs = 0U;
    size_t i;
    size_t len;

    if (status == 'V') {
        snprintf(dst, dst_sz, "$GPRMC,%02lu%02lu%02lu.00,V,,,,,,,151226,,,N",
                 (unsigned long)hh, (unsigned long)mm, (unsigned long)ss);
    } else {
        snprintf(dst, dst_sz, "$GPRMC,%02lu%02lu%02lu.00,A,%02lu%02lu.%05lu,%c,%03lu%02lu.%05lu,%c,0.0,0.0,151226,,,A",
                 (unsigned long)hh, (unsigned long)mm, (unsigned long)ss,
                 (unsigned long)lat_d, (unsigned long)lat_m_int, (unsigned long)lat_m_frac, ns,
                 (unsigned long)lon_d, (unsigned long)lon_m_int, (unsigned long)lon_m_frac, ew);
    }
    len = strlen(dst);
    for (i = 1U; i < len; i++) {
        cs ^= (uint8_t)dst[i];
    }
    snprintf(dst + len, dst_sz - len, "*%02X\r\n", (unsigned int)cs);
}

static void make_raw(GpsRaw *raw, uint32_t time_sec, int32_t lat_e6, int32_t lon_e6, uint8_t fix_valid) {
    memset(raw, 0, sizeof(*raw));
    raw->time_sec = time_sec;
    raw->lat_e6 = lat_e6;
    raw->lon_e6 = lon_e6;
    raw->fix_valid = fix_valid;
    raw->checksum_ok = 1U;
    raw->sentence_ok = 1U;
}

static void test_valid_rmc_parsing(void) {
    GpsParserState ps;
    GpsRaw raw;
    uint8_t got = 0U;

    gps_parser_init(&ps);
    feed_string(&ps, "$GPGGA,120000.00,0653.4888,S,10736.63954,E,1,08,1.0,768.0,M,0.0,M,,*44\r\n", &raw, &got);
    check_cond(got == 0U, "t1_ignore_gpgga");

    feed_string(&ps, "$GPRMC,120000.00,A,0653.4888,S,10736.63954,E,0.0,0.0,151226,,,A*71\r\n", &raw, &got);
    check_cond(got == 1U, "t1_gprmc_got");
    check_cond(raw.checksum_ok == 1U && raw.sentence_ok == 1U && raw.fix_valid == 1U, "t1_gprmc_flags");
    check_cond(raw.time_sec == 43200UL, "t1_gprmc_time");
    check_cond(raw.lat_e6 == -6891480L, "t1_gprmc_lat");
    check_cond(raw.lon_e6 == 107610659L, "t1_gprmc_lon");

    feed_string(&ps, "$GNRMC,120001.00,A,0653.4888,S,10736.63954,E,0.0,0.0,151226,,,A*6E\r\n", &raw, &got);
    check_cond(got == 1U, "t1_gnrmc_got");
    check_cond(raw.checksum_ok == 1U && raw.sentence_ok == 1U && raw.fix_valid == 1U, "t1_gnrmc_flags");
    check_cond(raw.time_sec == 43201UL, "t1_gnrmc_time");
    check_cond(ps.valid_count == 2UL && ps.corrupt_count == 0UL, "t1_counts");
}

static void test_corrupt_and_overflow_recovery(void) {
    GpsParserState ps;
    GpsRaw raw;
    uint8_t got = 0U;
    char long_line[130];
    size_t i;

    gps_parser_init(&ps);
    feed_string(&ps, "$GPRMC,120000.00,A,0653.4888,S,10736.63954,E,0.0,0.0,151226,,,A*FF\r\n", &raw, &got);
    check_cond(got == 1U && raw.checksum_ok == 0U && raw.sentence_ok == 0U, "t2_bad_checksum");

    feed_string(&ps, "$GPRMC,120000.00,A,0653$GPRMC,120000.00,A,0653.4888,S,10736.63954,E,0.0,0.0,151226,,,A*71\r\n", &raw, &got);
    check_cond(got == 1U && raw.checksum_ok == 1U && raw.sentence_ok == 1U && raw.lat_e6 == -6891480L, "t2_truncated_recovery");

    long_line[0] = '$';
    for (i = 1U; i < 120U; i++) {
        long_line[i] = 'X';
    }
    long_line[120] = '\r';
    long_line[121] = '\n';
    long_line[122] = '\0';
    feed_string(&ps, long_line, &raw, &got);
    check_cond(got == 0U && ps.corrupt_count >= 2UL, "t2_overflow_counted");

    feed_string(&ps, "$GNRMC,120001.00,A,0653.4888,S,10736.63954,E,0.0,0.0,151226,,,A*6E\r\n", &raw, &got);
    check_cond(got == 1U && raw.checksum_ok == 1U && raw.sentence_ok == 1U, "t2_post_overflow_valid");
}

static void test_nofix_gap_and_pace_recovery(void) {
    GpsParserState ps;
    GpsFilterState fs;
    GpsRaw raw;
    GpsFiltered filt;
    char line[128];
    uint8_t got = 0U;

    gps_parser_init(&ps);
    gps_filter_init(&fs);

    make_rmc_sentence(line, sizeof(line), 43200UL, 'A', -6891480L, 107610659L);
    feed_string(&ps, line, &raw, &got);
    gps_filter_update(&fs, &raw, &filt);
    check_cond(got == 1U && filt.fix_valid == 1U && filt.lat_e6 == -6891480L, "t3_initial_fix");

    make_rmc_sentence(line, sizeof(line), 43205UL, 'V', 0L, 0L);
    feed_string(&ps, line, &raw, &got);
    gps_filter_update(&fs, &raw, &filt);
    check_cond(got == 1U && raw.sentence_ok == 1U && raw.fix_valid == 0U, "t3_nofix_parsed");
    check_cond(filt.fix_valid == 0U && filt.has_position == 1U && filt.lat_e6 == -6891480L, "t3_nofix_hold_pos");
    check_cond(fs.last_valid_time_sec == 43200UL, "t3_last_valid_time_preserved");

    make_rmc_sentence(line, sizeof(line), 43215UL, 'A', -6890940L, 107610659L);
    feed_string(&ps, line, &raw, &got);
    gps_filter_update(&fs, &raw, &filt);
    check_cond(got == 1U && filt.fix_valid == 1U && filt.jump_rejected == 0U, "t3_recovery_accepted");
    check_cond(filt.gap_sec == 15UL, "t3_gap_15s");
    check_cond(filt.implied_speed_cmps >= 380U && filt.implied_speed_cmps <= 420U, "t3_pace_approx_4mps");
    check_cond(filt.reanchored == 1U && abs(filt.lat_e6 - (-6890940L)) <= 2L, "t3_reanchored_straight_line");
}

static void test_single_jump_rejection(void) {
    GpsFilterState fs;
    GpsRaw raw;
    GpsFiltered filt;

    gps_filter_init(&fs);
    make_raw(&raw, 43200UL, -6891480L, 107610659L, 1U);
    gps_filter_update(&fs, &raw, &filt);

    make_raw(&raw, 43201UL, -6886980L, 107610659L, 1U);
    gps_filter_update(&fs, &raw, &filt);
    check_cond(filt.jump_rejected == 1U, "t4_jump_rejected");
    check_cond(filt.lat_e6 == -6891480L && filt.lon_e6 == 107610659L, "t4_position_held");
    check_cond(fs.total_jumps_rejected == 1UL, "t4_jump_counter");
}

static void test_three_jumps_reanchor(void) {
    GpsFilterState fs;
    GpsRaw raw;
    GpsFiltered filt;

    gps_filter_init(&fs);
    make_raw(&raw, 43200UL, -6891480L, 107610659L, 1U);
    gps_filter_update(&fs, &raw, &filt);

    make_raw(&raw, 43201UL, -6886980L, 107610659L, 1U);
    gps_filter_update(&fs, &raw, &filt);
    check_cond(filt.jump_rejected == 1U && filt.reanchored == 0U, "t5_jump_1_rejected");

    make_raw(&raw, 43202UL, -6886970L, 107610659L, 1U);
    gps_filter_update(&fs, &raw, &filt);
    check_cond(filt.jump_rejected == 1U && filt.reanchored == 0U, "t5_jump_2_rejected");

    make_raw(&raw, 43203UL, -6886960L, 107610659L, 1U);
    gps_filter_update(&fs, &raw, &filt);
    check_cond(filt.jump_rejected == 0U && filt.reanchored == 1U, "t5_jump_3_reanchored");
    check_cond(filt.lat_e6 == -6886960L, "t5_reanchored_coords");
}

static void test_stationary_ema_smoothing(void) {
    static const int32_t jitter_lat[10] = { 0, 30, -25, 28, -30, 22, -20, 26, -24, 18 };
    static const int32_t jitter_lon[10] = { 0, -25, 30, -22, 26, -28, 24, -18, 22, -16 };
    const int32_t base_lat = -6891480L;
    const int32_t base_lon = 107610659L;
    GpsFilterState fs;
    GpsRaw raw;
    GpsFiltered filt;
    int32_t max_raw_dev = 0L;
    int32_t max_filt_dev = 0L;
    uint32_t i;

    gps_filter_init(&fs);
    for (i = 0UL; i < 10UL; i++) {
        int32_t rlat = base_lat + jitter_lat[i];
        int32_t rlon = base_lon + jitter_lon[i];
        int32_t dlat = abs(rlat - base_lat);
        int32_t dlon = abs(rlon - base_lon);
        make_raw(&raw, 43200UL + i, rlat, rlon, 1U);
        gps_filter_update(&fs, &raw, &filt);
        if (i > 0UL) {
            int32_t fdlat = abs(filt.lat_e6 - base_lat);
            int32_t fdlon = abs(filt.lon_e6 - base_lon);
            if (dlat > max_raw_dev) { max_raw_dev = dlat; }
            if (dlon > max_raw_dev) { max_raw_dev = dlon; }
            if (fdlat > max_filt_dev) { max_filt_dev = fdlat; }
            if (fdlon > max_filt_dev) { max_filt_dev = fdlon; }
        }
    }
    check_cond(max_filt_dev < max_raw_dev, "t6_ema_reduces_stationary_jitter");
}

int main(void) {
    test_valid_rmc_parsing();
    test_corrupt_and_overflow_recovery();
    test_nofix_gap_and_pace_recovery();
    test_single_jump_rejection();
    test_three_jumps_reanchor();
    test_stationary_ema_smoothing();

    printf("Tests run: %lu, Failed: %lu\n", (unsigned long)g_tests_run, (unsigned long)g_tests_failed);
    if (g_tests_failed == 0U) {
        printf("ALL TESTS PASSED\n");
        return 0;
    }
    return 1;
}
