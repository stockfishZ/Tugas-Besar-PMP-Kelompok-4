//Thoriq Al Maududi 13224054
//Program utama PC
#include <stdio.h>
#include "pc_analyzer.h"

int main(int argc, char **argv) {
    GeoPoint poly[PC_MAX_POLY_VERTICES];
    uint16_t poly_count = 0U;
    AnalysisSummary summary;
    uint8_t ok = 0U;

    if (argc < 5) {
        printf("Pemakaian: %s <log.csv> <boundary.csv> <report.txt> <plot.svg>\n", argv[0]);
        return 1;
    }

    pc_load_polygon_csv(argv[2], poly, PC_MAX_POLY_VERTICES, &poly_count);
    pc_analyze_csv(argv[1], &summary, &ok);
    if (!ok) {
        printf("Gagal analisis CSV: %s\n", argv[1]);
        return 1;
    }

    pc_write_report_txt(argv[3], &summary, &ok);
    if (!ok) {
        printf("Gagal tulis laporan: %s\n", argv[3]);
        return 1;
    }

    pc_generate_svg(argv[1], poly, poly_count, argv[4], &ok);
    if (!ok) {
        printf("Gagal buat SVG: %s\n", argv[4]);
        return 1;
    }

    printf("Total=%lu Valid=%lu NoFix=%lu Jump=%lu Unknown=%lu RMS_Raw=%.2fm RMS_Filt=%.2fm\n",
           (unsigned long)summary.total_rows,
           (unsigned long)summary.valid_fix_rows,
           (unsigned long)summary.nofix_rows,
           (unsigned long)summary.jump_rows,
           (unsigned long)summary.unknown_rows,
           summary.raw_rms_m,
           summary.filt_rms_m);
    return 0;
}
