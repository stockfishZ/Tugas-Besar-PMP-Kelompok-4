//Rafa Satria Pratama 13224074
//Parser NMEA
#ifndef GPS_PARSER_H
#define GPS_PARSER_H

#include <stdint.h>
#include "../common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GPS_LINE_BUF_SIZE 96U

typedef struct {
    char buf[GPS_LINE_BUF_SIZE];
    uint8_t idx;
    uint8_t in_sentence;
    uint8_t overflow_flag;
    uint32_t corrupt_count;
    uint32_t valid_count;
} GpsParserState;

void gps_parser_init(GpsParserState *st);
void gps_parser_feed_char(GpsParserState *st, char c, GpsRaw *out, uint8_t *has_new_sample);
void gps_parse_rmc_line(const char *line, GpsRaw *out);

#ifdef __cplusplus
}
#endif

#endif
