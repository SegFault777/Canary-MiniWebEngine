/* SPDX-License-Identifier: GPL-3.0-only */
/* AV1 block parsing (AVIF stage 2c, work in progress). So far: coefficient scan order selection (5.11.41 "get scan function").
 * Include after mwe_av1.h. TX sizes and types are the specification's numbers. */
#ifndef MWE_AV1BLK_H
#define MWE_AV1BLK_H

/* Number of coefficients a transform of this size codes: at most 32 x 32 (the rest of a 64-point transform is zero). */
static int av1_scan_len(int tx) {
    int w = av1_Tx_Width[tx], h = av1_Tx_Height[tx];
    return (w < 32 ? w : 32) * (h < 32 ? h : 32);
}

/* get_scan( txSz ) for PlaneTxType `type`. Row / column scans exist only up to 16 x 16; the transform sets never pair a
 * one-dimensional type with a larger size, so a damaged stream that did would get the default scan (right length). */
static const unsigned short *av1_get_scan(int tx, int type) {
#define AV1_S(s) { av1_Default_Scan_##s, av1_Mrow_Scan_##s, av1_Mcol_Scan_##s }
#define AV1_D(s) { av1_Default_Scan_##s, av1_Default_Scan_##s, av1_Default_Scan_##s }
    static const unsigned short *const scans[19][3] = {   /* in TX_* order */
        AV1_S(4x4), AV1_S(8x8), AV1_S(16x16), AV1_D(32x32), AV1_D(32x32),
        AV1_S(4x8), AV1_S(8x4), AV1_S(8x16), AV1_S(16x8), AV1_D(16x32), AV1_D(32x16), AV1_D(32x32), AV1_D(32x32),
        AV1_S(4x16), AV1_S(16x4), AV1_D(8x32), AV1_D(32x8), AV1_D(16x32), AV1_D(32x16),
    };
#undef AV1_S
#undef AV1_D
    /* IDTX (9) and the two-dimensional types use the default scan, V_* (10, 12, 14) the row scan, H_* (11, 13, 15) the column scan */
    return scans[tx][type < 10 ? 0 : (type & 1) ? 2 : 1];
}

#endif
