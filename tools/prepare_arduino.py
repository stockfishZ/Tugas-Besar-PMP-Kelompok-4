#!/usr/bin/env python3
"""Create an Arduino IDE-compatible sketch without copying files into the team's source tree."""
from pathlib import Path
import argparse, shutil
ROOT=Path(__file__).resolve().parents[1]
a=argparse.ArgumentParser();a.add_argument('output',type=Path,help='Parent directory for generated tracker/ sketch');args=a.parse_args()
src=ROOT/'arduino/src';dest=args.output.resolve()/'tracker'
if dest.exists():raise SystemExit(f'{dest} already exists; choose a fresh output directory')
for p in ('gps/gps_parser.c','gps/gps_filter.c','logger/logger.c','geofence/geofence.c','geofence/alert_fsm.c'):
    if not (src/p).is_file():raise SystemExit(f'Missing team module: {src/p}')
if '#define CAMPUS_VERTEX_COUNT 0U' in (src/'geofence/campus_boundary.h').read_text():raise SystemExit('Generate verified campus boundary before compiling.')
dest.mkdir(parents=True);shutil.copytree(src,dest/'src',ignore=shutil.ignore_patterns('.gitkeep'))
(dest/'tracker.ino').write_text((ROOT/'arduino/tracker/tracker.ino').read_text().replace('"../src/','"src/'))
print('Open',dest/'tracker.ino','in Arduino IDE. Select Arduino Uno.')
