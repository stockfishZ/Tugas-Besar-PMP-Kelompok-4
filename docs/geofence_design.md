# Geofence + alert subsystem

## Import into existing team repository
Copy the package files into the existing repository root, preserving paths. Existing common/types.h, geofence.h, alert_fsm.h and GPS modules are required and are not overwritten. logger.c is owned by the other teammate and is required for the final sketch. Commit only after reviewing the changes.

## Boundary acquisition (not yet configured)
Candidate: https://www.openstreetmap.org/way/177629384 (named Institut Teknologi Bandung, source https://mapcarta.com/32593906). The raw geometry could not be retrieved in the development environment. Do not claim campus validation yet. The empty CSV/header are intentionally non-operational, not actual map data.

From repository root, run `python tools/fetch_osm_boundary.py` on an internet-connected computer. Or paste config/osm_query.overpassql into https://overpass-turbo.eu and export GeoJSON to config/osm_ganesha.geojson. Review the outline against the main campus, excluding Sabuga and Masjid Salman. If it is the correct polygon, run `python tools/osm_boundary.py config/osm_ganesha.geojson --id way/177629384`. If more than 24 vertices, try `--tolerance-m 1`, increase only if justified by comparing boundary deviation and the map. The script refuses unsupported holes or disconnected regions, invalid topology and unapproved >24 vertices. Report the measured vertex-to-edge deviation; this is not a proof of physical boundary accuracy or full Hausdorff distance. The output is CSV, generated C header and boundary_source.json. Preserve OSM export for reproducibility, with attribution © OpenStreetMap contributors, ODbL 1.0 https://www.openstreetmap.org/copyright. For a changed boundary rerun conversion; no algorithm changes needed. If OSM shape includes excluded facilities, first export/edit the allowed ring in a GIS tool and retain provenance.

## Algorithms
Ray casting: x=lon_e6, y=lat_e6. For edges straddling y, x_intersection-x = cross/dy, where cross=(bx-ax)(y-ay)-(by-ay)(x-ax). Toggle parity when cross and dy have the same sign. Exact points on the polygon boundary are treated as inside. 64-bit intermediate products, no float or malloc, O(N) runtime and O(1) working memory. Assumes simple polygon, local campus not crossing antimeridian. Coordinates checked within latitude/longitude domain. Maximum vertex payload = 24*8=192 bytes; on AVR built-in vertices use PROGMEM, supplied test polygons use RAM.

FSM: 3 consecutive accepted outside samples -> WARNING, 6 -> EMERGENCY; 3 consecutive inside -> SAFE. Invalid samples reset both streaks but do not clear active alarms. Counters saturate, event counts increment on state entry only. Emergency output is a level signal; do not connect to a brake or wheel lock. At 1Hz, ideal threshold delays after first outside sample are 2 and 5 seconds, respectively; filtering, phase and invalid samples can add delay. These thresholds are from the team header, recovery is a design choice, not empirically optimized.

Contract limitation: TrackerStatus.inside_geofence is binary and lacks UNKNOWN, so 0 on unusable data is not confirmed outside. PC must distinguish using available validity flags; for rejected jumps, ask logger owner to add a jump_rejected or decision_valid column, since GPS fix may remain true. No fix at startup means alarm inactive, not evidence the bike is safely inside. Missing campus config disables classification. The wrapper deduplicates valid RMC epochs (one tick per second) and resets streaks after 3s without a complete valid sentence. Reanchor behavior is inherited from GPS filter; it is not proof the location is correct. This design uses temporal hysteresis, not a metric boundary buffer.

## Hardware integration
Default prototype pins: GPS TX -> Arduino D4 (SoftwareSerial RX), Arduino D3 TX unused unless receiver config is needed; verify GPS module logic levels, supply and baud before wiring. Built-in LED warning, D7 emergency HIGH level into a suitable high-impedance input or indicator circuit. Serial PC 115200, GPS 9600 assumed; verify device and change constants if needed. GPS output RMC at 1Hz assumed. Use `python tools/prepare_arduino.py build` to stage a standard Arduino sketch (Arduino IDE compiles the sketch's src/ recursively). Open build/tracker/tracker.ino. This staging avoids duplicate compilation and leaves canonical source untouched. Do not connect emergency to automatic physical braking.

## Unit tests
`gcc -std=c11 -Wall -Wextra -Werror -pedantic -Iarduino/src tests/test_geofence_alert.c arduino/src/geofence/geofence.c arduino/src/geofence/alert_fsm.c -o test_geofence_alert`
Run `./test_geofence_alert` (Windows: test_geofence_alert.exe). Host test results in unit_test_result.txt: 31 assertions, zero failures, tested with GCC and UBSan using the matching relevant header declarations. Synthetic polygons are not ITB geography. AVR compiler/hardware, actual OSM shape, logger integration and field tests are NOT verified.

## Field test (record actual measurements)
1. Walk just inside boundary with GPS fix; record start/end and count false warning transitions (ground truth inside).
2. Walk out via a safe gate; note crossing time independently, warning timestamp, emergency timestamp. Latency = event time - crossing time. Repeat in both directions. Re-enter and verify recovery. Use consistent UTC or elapsed reference.
3. Observe no-fix while alarm active; verify alarm remains active; repeat after recovering valid GPS.
4. Compile Uno sketch and record flash bytes and global SRAM bytes from IDE output. Global SRAM is not peak runtime SRAM; stack and serial buffers matter. Do not report estimates as measured values.
