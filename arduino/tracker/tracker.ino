#include <SoftwareSerial.h>
#include "../src/gps/gps_parser.h"
#include "../src/gps/gps_filter.h"
#include "../src/geofence/geofence.h"
#include "../src/geofence/alert_fsm.h"
#include "../src/logger/logger.h"
#include <string.h>

/* Prototype defaults: confirm GPS voltage/baud and wiring before power-on. */
static const uint8_t GPS_RX_PIN = 4, GPS_TX_PIN = 3;
static const uint8_t WARNING_PIN = LED_BUILTIN, EMERGENCY_PIN = 7;
static const unsigned long GPS_BAUD = 9600, PC_BAUD = 115200;
/* For a 1 Hz RMC source: 3 missed periods break the confirmation streak. */
static const unsigned long SAMPLE_TIMEOUT_MS = 3000;
static SoftwareSerial gpsSerial(GPS_RX_PIN, GPS_TX_PIN);
static GpsParserState parser;
static GpsFilterState filter;
static GeofencePoly polygon;
static AlertFsmState fsm;
static GpsRaw raw;
static GpsFiltered filt;
static TrackerStatus status;
static char logbuf[LOGGER_BUF_SIZE];
static unsigned long last_sample_ms;
static uint32_t last_epoch;
static uint8_t have_epoch, timed_out;

static void outputs(void) {
    digitalWrite(WARNING_PIN, status.warning_flag ? HIGH : LOW);
    digitalWrite(EMERGENCY_PIN, status.emergency_trigger ? HIGH : LOW);
}

static void emit_row(void) {
    logger_format_row(&raw, &filt, &status, logbuf, sizeof(logbuf));
    Serial.print(logbuf);
    size_t n = strlen(logbuf);
    if (!n || logbuf[n-1] != '\n') Serial.println();
}

void setup(void) {
    pinMode(WARNING_PIN, OUTPUT);
    pinMode(EMERGENCY_PIN, OUTPUT);
    Serial.begin(PC_BAUD);
    gpsSerial.begin(GPS_BAUD);
    gps_parser_init(&parser);
    gps_filter_init(&filter);
    geofence_init_ganesha(&polygon);
    alert_fsm_init(&fsm);
    last_sample_ms = millis();
    outputs();
    if (polygon.count < 3U) Serial.println(F("# ERROR: campus boundary not configured; alert classification disabled"));
    logger_format_header(logbuf, sizeof(logbuf));
    Serial.print(logbuf);
    size_t n = strlen(logbuf);
    if (!n || logbuf[n-1] != '\n') Serial.println();
}

void loop(void) {
    /* Check timeout before draining pending serial data. */
    if (!timed_out && (unsigned long)(millis() - last_sample_ms) >= SAMPLE_TIMEOUT_MS) {
        timed_out = 1U;
        have_epoch = 0U;
        memset(&raw, 0, sizeof(raw));
        gps_filter_update(&filter, &raw, &filt);
        alert_fsm_update(&fsm, 0U, 0U, &status);
        outputs();
        emit_row();
    }
    while (gpsSerial.available() > 0) {
        uint8_t fresh = 0U, inside = 0U;
        gps_parser_feed_char(&parser, (char)gpsSerial.read(), &raw, &fresh);
        if (!fresh) continue;
        /* RMC has second-resolution time in the shared contract. Count each epoch once. */
        if (raw.sentence_ok && raw.checksum_ok) {
            if (have_epoch && raw.time_sec == last_epoch) continue;
            last_epoch = raw.time_sec;
            have_epoch = 1U;
            last_sample_ms = millis();
            timed_out = 0U;
        }
        gps_filter_update(&filter, &raw, &filt);
        uint8_t usable = (uint8_t)(filt.fix_valid && filt.has_position && !filt.jump_rejected && polygon.count >= 3U);
        if (usable) geofence_check_point(&polygon, filt.lat_e6, filt.lon_e6, &inside);
        alert_fsm_update(&fsm, usable, inside, &status);
        outputs();
        emit_row();
    }
}
