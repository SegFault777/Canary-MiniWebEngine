/* SPDX-License-Identifier: GPL-3.0-only */
/* AV1 block parsing (AVIF stage 2c, work in progress). So far: coefficient scan order selection (5.11.41) and the partition tree (5.11.4).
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

/* ---- partition tree ------------------------------------------------------------------------------------------------------------ */
enum { AV1_P_NONE, AV1_P_HORZ, AV1_P_VERT, AV1_P_SPLIT, AV1_P_HORZ_A, AV1_P_HORZ_B, AV1_P_VERT_A, AV1_P_VERT_B,
       AV1_P_HORZ_4, AV1_P_VERT_4 };
#define AV1_B8X8 3
#define AV1_B128 15

typedef struct Av1Part {
    Av1Sym *sym; Av1Cdf *cdf;
    int mi_rows, mi_cols;                       /* frame size in 4x4 units (always even) */
    int row0, row1, col0, col1;                 /* tile bounds: MiRowStart/End, MiColStart/End */
    unsigned char *mi_sizes;                    /* mi_rows * mi_cols block sizes, written here for every decoded block */
    void (*block)(struct Av1Part *p, int r, int c, int size);   /* decode_block */
    void *user;
} Av1Part;

static void av1_part_block(Av1Part *p, int r, int c, int size) {
    int x, y, w = av1_Num_4x4_Blocks_Wide[size], h = av1_Num_4x4_Blocks_High[size];
    p->block(p, r, c, size);
    for (y = r; y < r + h && y < p->mi_rows; y++)
        for (x = c; x < c + w && x < p->mi_cols; x++) p->mi_sizes[(size_t)y * p->mi_cols + x] = (unsigned char)size;
}

/* split_or_horz (vert = 0) and split_or_vert (vert = 1): a two-symbol CDF summed from the partition CDF; not adapted. */
static int av1_split_or(Av1Sym *s, const unsigned short *pc, int size, int vert) {
    static const unsigned char types[2][6] = {
        { AV1_P_VERT, AV1_P_SPLIT, AV1_P_HORZ_A, AV1_P_VERT_A, AV1_P_VERT_B, AV1_P_VERT_4 },
        { AV1_P_HORZ, AV1_P_SPLIT, AV1_P_HORZ_A, AV1_P_HORZ_B, AV1_P_VERT_A, AV1_P_HORZ_4 } };
    unsigned short two[3]; int i, psum = 0, n = size == AV1_B128 ? 5 : 6;
    for (i = 0; i < n; i++) psum += pc[types[vert][i]] - pc[types[vert][i] - 1];
    two[0] = (unsigned short)((1 << 15) - psum); two[1] = 1 << 15; two[2] = 0;
    return av1_sym_read(s, two, 2);
}

/* decode_partition( r, c, bSize ); bSize is a square block size. */
static void av1_decode_partition(Av1Part *p, int r, int c, int size) {
    int n4, half, q, rows, cols, bsl, ctx, type, sub, split, i;
    if (r >= p->mi_rows || c >= p->mi_cols) return;
    n4 = av1_Num_4x4_Blocks_Wide[size]; half = n4 >> 1; q = half >> 1;
    rows = r + half < p->mi_rows; cols = c + half < p->mi_cols;
    if (size < AV1_B8X8) type = AV1_P_NONE;
    else if (!rows && !cols) type = AV1_P_SPLIT;
    else {
        unsigned short *pc; int N, above, left;
        bsl = av1_Mi_Width_Log2[size];
        above = r - 1 >= p->row0 && av1_Mi_Width_Log2[p->mi_sizes[(size_t)(r - 1) * p->mi_cols + c]] < bsl;
        left = c - 1 >= p->col0 && av1_Mi_Height_Log2[p->mi_sizes[(size_t)r * p->mi_cols + c - 1]] < bsl;
        ctx = left * 2 + above;
        switch (bsl) {
        case 1: pc = p->cdf->Partition_W8_Cdf[ctx]; N = 4; break;
        case 2: pc = p->cdf->Partition_W16_Cdf[ctx]; N = 10; break;
        case 3: pc = p->cdf->Partition_W32_Cdf[ctx]; N = 10; break;
        case 4: pc = p->cdf->Partition_W64_Cdf[ctx]; N = 10; break;
        default: pc = p->cdf->Partition_W128_Cdf[ctx]; N = 8; break;
        }
        if (rows && cols) type = av1_sym_read(p->sym, pc, N);
        else if (cols) type = av1_split_or(p->sym, pc, size, 0) ? AV1_P_SPLIT : AV1_P_HORZ;
        else type = av1_split_or(p->sym, pc, size, 1) ? AV1_P_SPLIT : AV1_P_VERT;
    }
    sub = av1_Partition_Subsize[type][size]; split = av1_Partition_Subsize[AV1_P_SPLIT][size];
    switch (type) {
    case AV1_P_NONE: av1_part_block(p, r, c, sub); break;
    case AV1_P_HORZ: av1_part_block(p, r, c, sub); if (rows) av1_part_block(p, r + half, c, sub); break;
    case AV1_P_VERT: av1_part_block(p, r, c, sub); if (cols) av1_part_block(p, r, c + half, sub); break;
    case AV1_P_SPLIT:
        av1_decode_partition(p, r, c, sub); av1_decode_partition(p, r, c + half, sub);
        av1_decode_partition(p, r + half, c, sub); av1_decode_partition(p, r + half, c + half, sub); break;
    case AV1_P_HORZ_A: av1_part_block(p, r, c, split); av1_part_block(p, r, c + half, split); av1_part_block(p, r + half, c, sub); break;
    case AV1_P_HORZ_B: av1_part_block(p, r, c, sub); av1_part_block(p, r + half, c, split); av1_part_block(p, r + half, c + half, split); break;
    case AV1_P_VERT_A: av1_part_block(p, r, c, split); av1_part_block(p, r + half, c, split); av1_part_block(p, r, c + half, sub); break;
    case AV1_P_VERT_B: av1_part_block(p, r, c, sub); av1_part_block(p, r, c + half, split); av1_part_block(p, r + half, c + half, split); break;
    case AV1_P_HORZ_4: for (i = 0; i < 4; i++) if (i < 3 || r + q * 3 < p->mi_rows) av1_part_block(p, r + q * i, c, sub); break;
    default: for (i = 0; i < 4; i++) if (i < 3 || c + q * 3 < p->mi_cols) av1_part_block(p, r, c + q * i, sub); break;
    }
}

#endif
