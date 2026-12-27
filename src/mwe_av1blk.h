/* SPDX-License-Identifier: GPL-3.0-only */
/* AV1 block parsing (AVIF stage 2c, work in progress). So far: coefficient scan order selection (5.11.41) the partition tree (5.11.4) and the intra mode symbols of a block.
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

/* ---- intra mode symbols of one block -------------------------------------------------------------------------------------------
 * The part of intra_frame_mode_info( ) after intrabc: y / uv mode, angle deltas, CFL alphas, filter intra, plus read_skip( ).
 * NOT here yet: segment id, cdef index, delta q / lf, intrabc and palette; a caller must not use this for a frame or block that
 * would code any of them (palette sits between the uv angle and filter intra). */
#define AV1_DC_PRED 0
#define AV1_V_PRED 1
#define AV1_D67_PRED 8                          /* V_PRED .. D67_PRED are the directional modes */
#define AV1_UV_CFL_PRED 13

typedef struct {
    unsigned char skip, y_mode, uv_mode, use_filter_intra, filter_intra_mode;
    signed char angle_y, angle_uv, cfl_u, cfl_v;
} Av1Modes;

/* ctx = number of skipped neighbours (above, left; 0 where unavailable) */
static int av1_read_skip(Av1Sym *s, Av1Cdf *c, int above_skip, int left_skip) {
    return av1_sym_read(s, c->Skip_Cdf[above_skip + left_skip], 2);
}

/* above_mode / left_mode: the neighbours' YModes, AV1_DC_PRED where unavailable. cfl_allowed: see av1_cfl_allowed. */
static void av1_read_intra_modes(Av1Sym *s, Av1Cdf *c, Av1Modes *m, int size, int above_mode, int left_mode,
                                 int has_chroma, int cfl_allowed, int filter_intra_enabled) {
    int big = size >= AV1_B8X8, bw = 4 * av1_Num_4x4_Blocks_Wide[size], bh = 4 * av1_Num_4x4_Blocks_High[size];
    m->uv_mode = AV1_DC_PRED; m->angle_y = m->angle_uv = m->cfl_u = m->cfl_v = 0; m->use_filter_intra = m->filter_intra_mode = 0;
    m->y_mode = (unsigned char)av1_sym_read(s, c->Intra_Frame_Y_Mode_Cdf[av1_Intra_Mode_Context[above_mode]][av1_Intra_Mode_Context[left_mode]], 13);
    if (big && m->y_mode >= AV1_V_PRED && m->y_mode <= AV1_D67_PRED)
        m->angle_y = (signed char)(av1_sym_read(s, c->Angle_Delta_Cdf[m->y_mode - AV1_V_PRED], 7) - 3);
    if (has_chroma) {
        m->uv_mode = (unsigned char)(cfl_allowed ? av1_sym_read(s, c->Uv_Mode_Cfl_Allowed_Cdf[m->y_mode], 14)
                                                 : av1_sym_read(s, c->Uv_Mode_Cfl_Not_Allowed_Cdf[m->y_mode], 13));
        if (m->uv_mode == AV1_UV_CFL_PRED) {
            static const unsigned char vctx[8] = { 0, 3, 0, 1, 4, 0, 2, 5 };     /* entries 2 and 5 are never used */
            int signs = av1_sym_read(s, c->Cfl_Sign_Cdf, 8), su = (signs + 1) / 3, sv = (signs + 1) % 3, a;   /* 0 zero, 1 neg */
            if (su) { a = 1 + av1_sym_read(s, c->Cfl_Alpha_Cdf[signs - 2], 16); m->cfl_u = (signed char)(su == 1 ? -a : a); }
            if (sv) { a = 1 + av1_sym_read(s, c->Cfl_Alpha_Cdf[vctx[signs]], 16); m->cfl_v = (signed char)(sv == 1 ? -a : a); }
        }
        if (big && m->uv_mode >= AV1_V_PRED && m->uv_mode <= AV1_D67_PRED)
            m->angle_uv = (signed char)(av1_sym_read(s, c->Angle_Delta_Cdf[m->uv_mode - AV1_V_PRED], 7) - 3);
    }
    if (filter_intra_enabled && m->y_mode == AV1_DC_PRED && bw <= 32 && bh <= 32) {
        m->use_filter_intra = (unsigned char)av1_sym_read(s, c->Filter_Intra_Cdf[size], 2);
        if (m->use_filter_intra) m->filter_intra_mode = (unsigned char)av1_sym_read(s, c->Filter_Intra_Mode_Cdf, 5);
    }
}

/* Whether uv_mode may be CFL: lossless needs a 4 x 4 chroma block, otherwise the luma block is at most 32 x 32. */
static int av1_cfl_allowed(int size, int lossless, int ssx, int ssy) {
    if (lossless) return av1_Subsampled_Size[size][ssx][ssy] == 0;              /* BLOCK_4X4 */
    return 4 * av1_Num_4x4_Blocks_Wide[size] <= 32 && 4 * av1_Num_4x4_Blocks_High[size] <= 32;
}

/* ---- CDEF index, delta q / lf, transform size ---------------------------------------------------------------------------------- */

/* read_cdef(): cdef_idx holds the four 64 x 64 entries of the current superblock, all -1 at its start. The caller skips the
 * call for skipped blocks, coded-lossless frames, disabled CDEF and intrabc frames. r, c, size describe the block. */
static void av1_read_cdef(Av1Sym *s, signed char cdef_idx[4], int r, int c, int size, int cdef_bits) {
    int i = (r >> 4 & 1) * 2 + (c >> 4 & 1), y, x, v;
    if (cdef_idx[i] != -1) return;
    v = (int)av1_sym_lit(s, cdef_bits);
    for (y = 0; y < av1_Num_4x4_Blocks_High[size] && y < 32; y += 16)
        for (x = 0; x < av1_Num_4x4_Blocks_Wide[size] && x < 32; x += 16)
            cdef_idx[((r + y) >> 4 & 1) * 2 + ((c + x) >> 4 & 1)] = (signed char)v;
}

/* The signed value shared by delta_q_abs and delta_lf_abs: a symbol below 3, or an escape with explicit bits. */
static int av1_read_delta(Av1Sym *s, unsigned short *cdf) {
    int a = av1_sym_read(s, cdf, 4);
    if (a == 3) { int n = (int)av1_sym_lit(s, 3) + 1; a = (int)av1_sym_lit(s, n) + (1 << n) + 1; }
    return a && av1_sym_lit(s, 1) ? -a : a;
}

/* read_delta_qindex(): the new CurrentQIndex. The caller handles ReadDeltas and the "whole superblock, skipped" case. */
static int av1_read_delta_q(Av1Sym *s, Av1Cdf *c, int qindex, int res) {
    int d = av1_read_delta(s, c->Delta_Q_Cdf);
    if (d) { qindex += d * (1 << res); qindex = qindex < 1 ? 1 : qindex > 255 ? 255 : qindex; }
    return qindex;
}

/* read_delta_lf() under the same conditions, plus delta_lf_present. */
static void av1_read_delta_lf(Av1Sym *s, Av1Cdf *c, int lf[4], int multi, int planes, int res) {
    int i, n = !multi ? 1 : planes > 1 ? 4 : 2;
    for (i = 0; i < n; i++) {
        int v = lf[i] + av1_read_delta(s, multi ? c->Delta_Lf_Multi_Cdf[i] : c->Delta_Lf_Cdf) * (1 << res);
        lf[i] = v < -63 ? -63 : v > 63 ? 63 : v;
    }
}

/* read_tx_size() in an intra frame. above_w / left_h: width / height of the neighbours' transforms in pixels, 0 if unavailable.
 * tx_mode is the frame header's (2 = TX_MODE_SELECT). */
static int av1_read_tx_size(Av1Sym *s, Av1Cdf *c, int size, int lossless, int tx_mode, int above_w, int left_h) {
    int tx, depth, max_depth, ctx, i;
    if (lossless) return 0;                                       /* TX_4X4 */
    tx = av1_Max_Tx_Size_Rect[size]; max_depth = av1_Max_Tx_Depth[size];
    if (size > 0 && tx_mode == 2) {
        ctx = (above_w >= av1_Tx_Width[tx]) + (left_h >= av1_Tx_Height[tx]);
        depth = av1_sym_read(s, max_depth == 4 ? c->Tx_64x64_Cdf[ctx] : max_depth == 3 ? c->Tx_32x32_Cdf[ctx]
                              : max_depth == 2 ? c->Tx_16x16_Cdf[ctx] : c->Tx_8x8_Cdf[ctx], max_depth > 1 ? 3 : 2);
        for (i = 0; i < depth; i++) tx = av1_Split_Tx_Size[tx];
    }
    return tx;
}

#endif
