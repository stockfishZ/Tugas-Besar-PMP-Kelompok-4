//FSM notifikasi
#ifndef ALERT_FSM_H
#define ALERT_FSM_H

#include <stdint.h>
#include "../common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ALERT_WARN_COUNT 3U
#define ALERT_EMERG_COUNT 6U

typedef struct {
    uint8_t outside_streak;
    uint8_t inside_streak;
    uint8_t current_state;
    uint32_t warning_count;
    uint32_t emergency_count;
} AlertFsmState;

void alert_fsm_init(AlertFsmState *st);
void alert_fsm_update(AlertFsmState *st, uint8_t fix_valid, uint8_t is_inside, TrackerStatus *out);

#ifdef __cplusplus
}
#endif

#endif
