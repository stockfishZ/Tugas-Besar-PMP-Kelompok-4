//Thoriq Al Maududi 13224054
//Format log CSV
#ifndef LOGGER_H
#define LOGGER_H

#include <stdint.h>
#include "../common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LOGGER_BUF_SIZE 128U

void logger_format_header(char *buf, uint16_t buf_size);
void logger_format_row(const GpsRaw *raw, const GpsFiltered *filt, const TrackerStatus *status, char *buf, uint16_t buf_size);

#ifdef __cplusplus
}
#endif

#endif
