#include "alert_fsm.h"
#include <string.h>

void alert_fsm_init(AlertFsmState *st) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->current_state = TRACKER_STATE_SAFE;
}

void alert_fsm_update(AlertFsmState *st, uint8_t fix_valid, uint8_t is_inside, TrackerStatus *out) {
    if (!st || !out) return;
    if (!fix_valid) {
        /* Invalid observations break a consecutive streak, never clear an alarm. */
        st->outside_streak = 0U;
        st->inside_streak = 0U;
    } else if (is_inside) {
        st->outside_streak = 0U;
        if (st->inside_streak < ALERT_WARN_COUNT) ++st->inside_streak;
        if (st->inside_streak >= ALERT_WARN_COUNT) st->current_state = TRACKER_STATE_SAFE;
    } else {
        st->inside_streak = 0U;
        if (st->outside_streak < ALERT_EMERG_COUNT) ++st->outside_streak;
        if (st->outside_streak >= ALERT_WARN_COUNT && st->current_state == TRACKER_STATE_SAFE) {
            st->current_state = TRACKER_STATE_WARNING;
            if (st->warning_count < UINT32_MAX) ++st->warning_count;
        }
        if (st->outside_streak >= ALERT_EMERG_COUNT && st->current_state == TRACKER_STATE_WARNING) {
            st->current_state = TRACKER_STATE_EMERGENCY;
            if (st->emergency_count < UINT32_MAX) ++st->emergency_count;
        }
    }
    /* Binary contract: 0 on invalid input is not a confirmed outside classification. */
    out->inside_geofence = (uint8_t)(fix_valid && is_inside);
    out->state = st->current_state;
    out->warning_flag = (uint8_t)(st->current_state != TRACKER_STATE_SAFE);
    out->emergency_trigger = (uint8_t)(st->current_state == TRACKER_STATE_EMERGENCY);
}
