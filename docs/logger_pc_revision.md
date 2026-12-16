# Revisi Logger & PC Analyzer — 16 Desember 2026

## Pemasangan
Paket ini hanya berisi bagian Thoriq (logger, PC analyzer, test dan hasilnya), bukan seluruh repository. Ekstrak isi ZIP ke root repository yang sudah memiliki modul GPS, geofence, FSM, shared types, dan boundary 22 vertex. Review perubahan sebelum commit. Jangan menimpa kode partner lain. Logger .c/.h tetap sama persis dengan ZIP asal; format CSV tetap 13 kolom. `AnalysisSummary` pada PC berubah; program utama dan test sudah disesuaikan. Catatan pribadi tidak disertakan.

## Lima perbaikan
1. `fix && !jump` menjadi proxy decision validity pada PC. Valid fix tetap dihitung secara terpisah. No-fix/rejected jump menjadi unknown, bukan outside. Invariant: inside + outside + unknown = total baris log yang valid secara format.
2. Metrik false warning lama dihapus: `recovery_alarm_rows` menghitung alarm yang sudah aktif pada 1–2 sampel inside berturut-turut, `inside_alarm_onset_count` menghitung transisi alarm baru saat inside, dan `inside_alarm_overrun_rows` menghitung alarm yang masih aktif setelah threshold recovery. Ini indikator konsistensi log, bukan pengukuran false warning fisik. Threshold recovery mengikuti `ALERT_WARN_COUNT` seperti implementasi FSM saat ini.
3. Test 2 diperpanjang dari 36 menjadi 42 sampel. Assertion memastikan FSM kembali SAFE dan satu recovery tercatat, dengan dua baris recovery dan tanpa onset/overrun anomali.
4. Semua path test menjadi relatif terhadap root repo; tidak ada drive-letter Windows. Jalankan dari root repository.
5. Latensi dihitung dari awal streak outside valid terakhir hingga rising edge warning/emergency. Inside, no-fix, rejected jump atau baris CSV malformed memutus streak. Alarm yang sudah aktif pada awal log bukan event baru. Laporkan first, count, min, max, mean; dukung rollover UTC tengah malam. Warning/emergency rows tetap dibedakan dari event counts. Test 4 memeriksa dua episode baru, interupsi dan rollover; Test 5 memeriksa anomali inside serta CSV malformed.

## Perbaikan tambahan
- RMS raw dan filtered menggunakan subset sampel yang sama (`fix && !jump`), masing-masing relatif terhadap centroid sendiri. RMS ini bukan akurasi absolut; pada data bergerak juga mencakup gerakan sebenarnya. Laporan menampilkan N/A apabila tidak ada sampel diterima.
- CSV parser memeriksa jumlah kolom, rentang koordinat/flag/waktu, numeric overflow dan trailing data. Malformed data diabaikan dan dihitung terpisah. Komentar/header bukan data.
- Plot memakai skala meter/piksel yang sama di kedua sumbu (aproksimasi lokal Bandung). Rejected raw jump diberi marker ungu, tidak masuk jalur filtered; jalur diputus pada sampel invalid. Plot bukan peta survei.

## Reproduksi pengujian (macOS / Linux)
Dari root repo:

```sh
mkdir -p data/synthetic data/output
cc -std=c11 -Wall -Wextra -Werror -pedantic \
  -Iarduino/src -Ipc/src tests/test_logger_pc.c \
  arduino/src/gps/gps_parser.c arduino/src/gps/gps_filter.c \
  arduino/src/geofence/geofence.c arduino/src/geofence/alert_fsm.c \
  arduino/src/logger/logger.c pc/src/pc_analyzer.c -lm -o /tmp/test_logger_pc
/tmp/test_logger_pc
```

PC analyzer standalone:

```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic \
  pc/src/pc_main.c pc/src/pc_analyzer.c -lm -o /tmp/pc_analyzer
/tmp/pc_analyzer data/synthetic/test2_boundary_walk.csv \
  config/campus_boundary.csv data/output/test2_report.txt data/output/test2_plot.svg
```

Test 1–3: synthetic NMEA → parser → filter → geofence → FSM → logger → PC analyzer. Test 4–5: CSV terkontrol khusus regression analyzer; bukan output GPS maupun pengukuran lapangan. Test 5 sengaja memuat tiga baris malformed. Test 4–5 tidak menghasilkan plot geografis karena koordinatnya bukan lintasan yang sesuai label.

## Hasil verifikasi
Dependency GPS, geofence, FSM, types dan campus_boundary.h dicocokkan byte-for-byte melalui Git blob SHA dengan commit 6bca39c6b135408dde5be5d7b9386e2ddfdfa306. Dependency tersebut hanya digunakan saat test dan tidak dimasukkan dalam paket.
- Host GCC C11, strict warnings, UBSan: 43 checks, 0 failed.
- Geofence/FSM regression terpisah: 31 assertions, 0 failures.
- PC main standalone compile: PASS; regenerate test1–3 report dan SVG: byte-identical dengan hasil integrated test. Ketiga SVG valid XML.
- Test 1: 20 accepted inside; RMS raw 3.365 m, filtered 0.607 m; 0 alarm.
- Test 2: 42 rows, 17 inside, 25 outside, warning 2 s, emergency 5 s, recovery 1 event/2 active recovery rows; kembali SAFE pada UTC second 43336.
- Test 3: 8 rows, 5 fix, 3 no-fix, 1 rejected jump, 4 inside, 0 outside, 4 unknown.
- Test 4: 2 warning, 2 emergency, 3 recovery transitions (termasuk recovery alarm awal); dua latensi warning masing-masing 2 s, dua emergency masing-masing 5 s.
- Test 5: 4 parsed rows, 3 malformed, 1 inside alarm onset, 2 inside overrun rows, no outside latency.

## Batasan
CSV belum memiliki kolom `decision_valid` dan `has_position`; proxy fix && !jump hanya benar untuk pipeline dengan polygon terkonfigurasi dan kontrak filter saat ini. Log harus lengkap dan terurut secara kronologis, dengan `time_sec` UTC detik dalam hari; gap yang tidak tercatat dan jam yang mundur bukan tengah malam tidak dapat diidentifikasi secara pasti. Latensi diukur dari streak yang teramati, bukan crossing fisik. Jika log dimulai di tengah streak, hasil latensi dapat tersensor. Test harness tidak menjalankan tracker.ino, SoftwareSerial, timeout millis, atau GPIO sebenarnya. Belum ada kompilasi AVR, pengukuran SRAM/flash, dan field test. Tidak ada perubahan pada GitHub.
