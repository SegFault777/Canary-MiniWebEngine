/* SPDX-License-Identifier: GPL-3.0-only */
/* AV1 block parsing (AVIF stage 2c, work in progress). So far: coefficient scan order selection (5.11.41) the partition tree (5.11.4) and the intra mode symbols of a block.
 * Include after mwe_av1.h. TX sizes and types are the specification's numbers. */
#ifndef MWE_AV1BLK_H
#define MWE_AV1BLK_H
#include "mwe_av1txfm.h"
#include "mwe_av1pred.h"
#include "mwe_av1lf.h"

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
    if (r >= p->row1 || c >= p->col1) return;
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
    unsigned char skip, y_mode, uv_mode, use_filter_intra, filter_intra_mode, palette;   /* palette: the block uses one */
    signed char angle_y, angle_uv, cfl_u, cfl_v;
} Av1Modes;

/* ctx = number of skipped neighbours (above, left; 0 where unavailable) */
static int av1_read_skip(Av1Sym *s, Av1Cdf *c, int above_skip, int left_skip) {
    return av1_sym_read(s, c->Skip_Cdf[above_skip + left_skip], 2);
}

/* above_mode / left_mode: the neighbours' YModes, AV1_DC_PRED where unavailable. cfl_allowed: see av1_cfl_allowed. */
static void av1_read_intra_modes(Av1Sym *s, Av1Cdf *c, Av1Modes *m, int size, int above_mode, int left_mode,
                                 int has_chroma, int cfl_allowed, int filter_intra_enabled, int screen_content) {
    int big = size >= AV1_B8X8, bw = 4 * av1_Num_4x4_Blocks_Wide[size], bh = 4 * av1_Num_4x4_Blocks_High[size];
    m->uv_mode = AV1_DC_PRED; m->angle_y = m->angle_uv = m->cfl_u = m->cfl_v = 0; m->use_filter_intra = m->filter_intra_mode = m->palette = 0;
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
    /* palette_mode_info( ): only the two flags; the colours of a palette block are not parsed, so the caller must stop on one.
     * No earlier block can have had a palette then, which makes the neighbour context of has_palette_y always 0. */
    if (screen_content && big && bw <= 64 && bh <= 64) {
        int bctx = av1_Mi_Width_Log2[size] + av1_Mi_Height_Log2[size] - 2;
        if (m->y_mode == AV1_DC_PRED && av1_sym_read(s, c->Palette_Y_Mode_Cdf[bctx][0], 2)) m->palette = 1;
        else if (has_chroma && m->uv_mode == AV1_DC_PRED && av1_sym_read(s, c->Palette_Uv_Mode_Cdf[0], 2)) m->palette = 1;
        if (m->palette) return;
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

/* ---- coefficients of one transform block (coeffs( ), intra blocks only) -------------------------------------------------------- */

/* Context of all_zero. above / left: OR-ed or max-ed neighbour levels over the transform's width / height inside the frame.
 * Luma: max level (full = the transform covers the whole block). Chroma: nonzero if any level or dc category is set
 * (bigger = the block is larger than the transform). */
static int av1_txb_skip_ctx(int plane, int above, int left, int full, int bigger) {
    int mx, mn;
    if (plane) return 7 + (above != 0) + (left != 0) + (bigger ? 3 : 0);
    above = above > 255 ? 255 : above; left = left > 255 ? 255 : left;
    mx = above > left ? above : left; mn = above < left ? above : left;
    if (full) return 0;
    if (!mx) return 1;
    if (!mn) return 2 + (mx > 3);
    return mx <= 3 ? 4 : mn <= 3 ? 5 : 6;
}

/* Context of dc_sign from the neighbours' dc categories summed as (+1 for 2, -1 for 1). */
static int av1_dc_sign_ctx(int sum) { return sum < 0 ? 1 : sum > 0 ? 2 : 0; }

typedef struct {
    /* in */
    int tx, plane, skip_ctx, dc_ctx;
    int lossless, qindex, reduced_tx_set;
    int intra_dir;                  /* YMode, or Filter_Intra_Mode_To_Intra_Dir[ ] with filter intra */
    int uv_mode;
    int luma_tx_type;               /* chroma ignores it: an intra chroma type follows from uv_mode */
    /* out */
    int tx_type, eob, cul_level, dc_category;
    int quant[1024];                /* by position in the (at most 32 wide) coefficient block; signed */
} Av1Coeffs;

static int av1_tx_set_intra(int tx, int reduced) {          /* 0 DCT only, 1 TX_SET_INTRA_1, 2 TX_SET_INTRA_2 */
    if (av1_Tx_Size_Sqr_Up[tx] >= 3) return 0;              /* TX_32X32 and up */
    return reduced || av1_Tx_Size_Sqr[tx] == 2 ? 2 : 1;
}

static void av1_read_coeffs(Av1Sym *s, Av1Cdf *c, Av1Coeffs *k) {
    int tx = k->tx, ptype = k->plane > 0, adj = av1_Adjusted_Tx_Size[tx];
    int bwl = av1_Tx_Width_Log2[adj], width = 1 << bwl, height = av1_Tx_Height[adj], area = width * height;
    int szctx = (av1_Tx_Size_Sqr[tx] + av1_Tx_Size_Sqr_Up[tx] + 1) >> 1, set = av1_tx_set_intra(tx, k->reduced_tx_set);
    int multi, ept, eob, shift, i, n, cls, type = 0, cul = 0;
    const unsigned short *scan; unsigned short *pc;

    memset(k->quant, 0, sizeof k->quant);
    k->eob = 0; k->cul_level = 0; k->dc_category = 0; k->tx_type = 0;
    if (av1_sym_read(s, c->Txb_Skip_Cdf[szctx][k->skip_ctx], 2)) return;                 /* all_zero */

    /* transform_type( ) is coded for luma only; compute_tx_type( ) derives the chroma one */
    if (!k->plane) {
        if (set && k->qindex > 0) {
            if (set == 1) type = av1_Tx_Type_Intra_Inv_Set1[av1_sym_read(s, c->Intra_Tx_Type_Set1_Cdf[av1_Tx_Size_Sqr[tx]][k->intra_dir], 7)];
            else type = av1_Tx_Type_Intra_Inv_Set2[av1_sym_read(s, c->Intra_Tx_Type_Set2_Cdf[av1_Tx_Size_Sqr[tx]][k->intra_dir], 5)];
        }
    } else if (!k->lossless && av1_Tx_Size_Sqr_Up[tx] <= 3) {
        type = av1_Mode_To_Txfm[k->uv_mode];
        if (!av1_Tx_Type_In_Set_Intra[set][type]) type = 0;
    }
    if (k->lossless || av1_Tx_Size_Sqr_Up[tx] > 3) type = 0;
    k->tx_type = type;
    cls = (type == 10 || type == 12 || type == 14) ? 2 : (type == 11 || type == 13 || type == 15) ? 1 : 0;  /* 2 vert, 1 horiz */
    scan = av1_get_scan(tx, type);

    /* end of block */
    multi = (av1_Tx_Width_Log2[tx] < 5 ? av1_Tx_Width_Log2[tx] : 5) + (av1_Tx_Height_Log2[tx] < 5 ? av1_Tx_Height_Log2[tx] : 5) - 4;
    switch (multi) {
    case 0: pc = c->Eob_Pt_16_Cdf[ptype][cls != 0]; break;
    case 1: pc = c->Eob_Pt_32_Cdf[ptype][cls != 0]; break;
    case 2: pc = c->Eob_Pt_64_Cdf[ptype][cls != 0]; break;
    case 3: pc = c->Eob_Pt_128_Cdf[ptype][cls != 0]; break;
    case 4: pc = c->Eob_Pt_256_Cdf[ptype][cls != 0]; break;
    case 5: pc = c->Eob_Pt_512_Cdf[ptype]; break;
    default: pc = c->Eob_Pt_1024_Cdf[ptype]; break;
    }
    ept = av1_sym_read(s, pc, 5 + multi) + 1;
    eob = ept < 2 ? ept : (1 << (ept - 2)) + 1;
    shift = ept - 3;
    if (shift >= 0) {
        if (av1_sym_read(s, c->Eob_Extra_Cdf[szctx][ptype][ept - 3], 2)) eob += 1 << shift;
        for (i = 1; i < ept - 2; i++) if (av1_sym_lit(s, 1)) eob += 1 << (ept - 3 - i);
    }
    if (eob > area) eob = area;
    k->eob = eob;

    /* levels, from the last coefficient back to the first */
    for (n = eob - 1; n >= 0; n--) {
        int pos = scan[n], row = pos >> bwl, col = pos - (row << bwl), level, mag = 0, ctx;
        if (n == eob - 1) {
            ctx = n == 0 ? 0 : n <= area / 8 ? 1 : n <= area / 4 ? 2 : 3;
            level = 1 + av1_sym_read(s, c->Coeff_Base_Eob_Cdf[szctx][ptype][ctx], 3);
        } else {
            for (i = 0; i < 5; i++) {
                int rr = row + av1_Sig_Ref_Diff_Offset[cls][i][0], rc = col + av1_Sig_Ref_Diff_Offset[cls][i][1];
                if (rr < height && rc < width) { int v = k->quant[(rr << bwl) + rc]; mag += v < 3 ? v : 3; }
            }
            ctx = (mag + 1) >> 1; if (ctx > 4) ctx = 4;
            if (cls) { int d = cls == 2 ? row : col; ctx += av1_Coeff_Base_Pos_Ctx_Offset[d < 2 ? d : 2]; }
            else if (!pos) ctx = 0;
            else ctx += av1_Coeff_Base_Ctx_Offset[tx][row < 4 ? row : 4][col < 4 ? col : 4];
            level = av1_sym_read(s, c->Coeff_Base_Cdf[szctx][ptype][ctx], 4);
        }
        if (level > 2) {
            mag = 0;
            for (i = 0; i < 3; i++) {
                int rr = row + av1_Mag_Ref_Offset_With_Tx_Class[cls][i][0], rc = col + av1_Mag_Ref_Offset_With_Tx_Class[cls][i][1];
                if (rr < height && rc < width) { int v = k->quant[(rr << bwl) + rc]; mag += v < 15 ? v : 15; }
            }
            mag = (mag + 1) >> 1; if (mag > 6) mag = 6;
            ctx = !pos ? mag : mag + ((cls == 0 ? row < 2 && col < 2 : cls == 1 ? col == 0 : row == 0) ? 7 : 14);
            pc = c->Coeff_Br_Cdf[szctx < 3 ? szctx : 3][ptype][ctx];
            for (i = 0; i < 4; i++) { int br = av1_sym_read(s, pc, 4); level += br; if (br < 3) break; }
        }
        k->quant[pos] = level;
    }

    /* signs and Golomb tails, first to last */
    for (n = 0; n < eob; n++) {
        int pos = scan[n], v = k->quant[pos], sign;
        if (!v) continue;
        sign = n ? (int)av1_sym_lit(s, 1) : av1_sym_read(s, c->Dc_Sign_Cdf[ptype][k->dc_ctx], 2);
        if (v > 14) {
            int len = 0, bit; unsigned x = 1;
            do { len++; bit = (int)av1_sym_lit(s, 1); } while (!bit && len < 21);    /* a legal value needs at most 20 */
            for (i = len - 2; i >= 0; i--) x = x * 2 + av1_sym_lit(s, 1);
            v = (int)((x + 14) & 0xFFFFF);
        }
        if (!pos && v > 0) k->dc_category = sign ? 1 : 2;
        cul += v; if (cul > 63) cul = 63;
        k->quant[pos] = sign ? -v : v;
    }
    k->cul_level = cul;
}

/* ---- tile decoding: blocks, residual, tile loop (syntax only, no pixels yet) --------------------------------------------------- */
typedef struct {
    const Av1Seq *seq; const Av1Frame *f;
    Av1Sym sym; Av1Cdf cdf; Av1Part part; Av1Coeffs co;
    int cur_q, delta_lf[4], read_deltas;
    signed char cdef_idx[4];
    unsigned char *y_mode, *skip, *tx_size, *uv_mode;        /* per 4 x 4 block */
    unsigned short *plane[3]; int stride[3];                 /* output samples; NULL = parse only */
    unsigned char decoded[3][35][35];                        /* BlockDecoded of the superblock, offset by 1 */
    int max_luma_w, max_luma_h;
    int dq[1024], res[4096];
    unsigned char *lf_tx[3];                                 /* LoopfilterTxSizes */
    signed char *lf_delta;                                   /* DeltaLFs, 4 per block */
    unsigned char *above_level[3], *above_dc[3], *left_level[3], *left_dc[3];    /* per 4 x 4 column / row of each plane */
    int unsupported;
    int ref_wiener[3][2][3], ref_sgr[3][2];                  /* loop restoration: previous coefficients of the tile */
    long blocks, coded_tx;                                   /* statistics */
} Av1Tiles;

static void av1_tile_predict(Av1Tiles *t, int pl, int r, int c, int size, int txs, int px, int py, int inner_x, int inner_y,
                             const Av1Modes *m);
static void av1_tile_reconstruct(Av1Tiles *t, int pl, int px, int py);

static void av1_tile_block(Av1Part *p, int r, int c, int size) {
    Av1Tiles *t = (Av1Tiles *)p->user; const Av1Seq *q = t->seq; const Av1Frame *f = t->f;
    int bw4 = av1_Num_4x4_Blocks_Wide[size], bh4 = av1_Num_4x4_Blocks_High[size], cols = p->mi_cols, rows = p->mi_rows;
    int au = r - 1 >= p->row0, al = c - 1 >= p->col0, lossless = f->lossless[0];
    int chroma = !(bh4 == 1 && q->sy && !(r & 1)) && !(bw4 == 1 && q->sx && !(c & 1)) && q->num_planes > 1;
    int x, y, pl, skip, tx, above_w, left_h, cx, cy, wch, hch, chunk;
    int sb = q->sb128 ? AV1_B128 : 12;
    size_t at = (size_t)r * cols + c;
    Av1Modes m;

    if (t->unsupported) return;                              /* the rest of the symbols cannot be trusted */
    t->blocks++;
    /* intra_frame_mode_info( ) */
    skip = av1_read_skip(&t->sym, &t->cdf, au ? t->skip[at - cols] : 0, al ? t->skip[at - 1] : 0);
    if (!(skip || f->coded_lossless || !q->cdef)) av1_read_cdef(&t->sym, t->cdef_idx, r, c, size, f->cdef_bits);
    if (t->read_deltas && !(size == sb && skip)) {
        t->cur_q = av1_read_delta_q(&t->sym, &t->cdf, t->cur_q, f->delta_q_res);
        if (f->delta_lf_present) av1_read_delta_lf(&t->sym, &t->cdf, t->delta_lf, f->delta_lf_multi, q->num_planes, f->delta_lf_res);
    }
    t->read_deltas = 0;
    av1_read_intra_modes(&t->sym, &t->cdf, &m, size, au ? t->y_mode[at - cols] : 0, al ? t->y_mode[at - 1] : 0, chroma,
                         av1_cfl_allowed(size, lossless, q->sx, q->sy), q->filter_intra, f->allow_sct);
    if (m.palette) { t->unsupported = 1; return; }
    /* read_block_tx_size( ) */
    above_w = au ? av1_Tx_Width[t->tx_size[at - cols]] : 0;
    left_h = al ? av1_Tx_Height[t->tx_size[at - 1]] : 0;
    tx = av1_read_tx_size(&t->sym, &t->cdf, size, lossless, f->tx_mode, above_w, left_h);
    for (y = r; y < r + bh4 && y < rows; y++)
        for (x = c; x < c + bw4 && x < cols; x++) {
            size_t k = (size_t)y * cols + x;
            for (pl = 0; pl < 4; pl++) t->lf_delta[k * 4 + pl] = (signed char)t->delta_lf[pl];
            t->y_mode[k] = m.y_mode; if (chroma) t->uv_mode[k] = m.uv_mode; t->skip[k] = (unsigned char)skip; t->tx_size[k] = (unsigned char)tx;
        }

    /* reset_block_context( ) and residual( ) */
    wch = bw4 > 16 ? bw4 >> 4 : 1; hch = bh4 > 16 ? bh4 >> 4 : 1;
    chunk = wch > 1 || hch > 1 ? 12 : size;                  /* 12 = BLOCK_64X64 */
    for (cy = 0; cy < hch; cy++) for (cx = 0; cx < wch; cx++)
        for (pl = 0; pl < 1 + 2 * chroma; pl++) {
            int sx = pl ? q->sx : 0, sy = pl ? q->sy : 0, txs = lossless ? 0 : tx, plsz, sw, sh, w4, h4, bx, by, i, j, k;
            int max4x = cols >> sx, max4y = rows >> sy;
            if (pl && !lossless) {                            /* get_tx_size( ) */
                txs = av1_Max_Tx_Size_Rect[av1_Subsampled_Size[size][sx][sy]];
                if (av1_Tx_Width[txs] == 64 || av1_Tx_Height[txs] == 64)
                    txs = av1_Tx_Width[txs] == 16 ? 9 : av1_Tx_Height[txs] == 16 ? 10 : 3;   /* 16X32, 32X16, 32X32 */
            }
            w4 = av1_Tx_Width[txs] >> 2; h4 = av1_Tx_Height[txs] >> 2;
            plsz = av1_Subsampled_Size[chunk][sx][sy];
            sw = av1_Num_4x4_Blocks_Wide[plsz]; sh = av1_Num_4x4_Blocks_High[plsz];
            bx = (c >> sx) + ((cx << 4) >> sx); by = (r >> sy) + ((cy << 4) >> sy);
            for (j = 0; j < sh; j += h4) for (i = 0; i < sw; i += w4) {
                int x4 = bx + i, y4 = by + j, level = 0, dc = 0;
                if (x4 * 4 >= (cols * 4) >> sx || y4 * 4 >= (rows * 4) >> sy) continue;
                if (t->plane[0]) av1_tile_predict(t, pl, r, c, size, txs, x4 * 4, y4 * 4, cx || i, cy || j, &m);
                if (!skip) {
                    int above = 0, left = 0, dcsum = 0, bs = av1_Subsampled_Size[size][sx][sy];
                    int bw = 4 * av1_Num_4x4_Blocks_Wide[bs], bh = 4 * av1_Num_4x4_Blocks_High[bs];
                    for (k = 0; k < w4; k++) if (x4 + k < max4x) {
                        int l = t->above_level[pl][x4 + k], d = t->above_dc[pl][x4 + k];
                        if (pl) above |= l | d; else if (l > above) above = l;
                        dcsum += d == 2 ? 1 : d == 1 ? -1 : 0;
                    }
                    for (k = 0; k < h4; k++) if (y4 + k < max4y) {
                        int l = t->left_level[pl][y4 + k], d = t->left_dc[pl][y4 + k];
                        if (pl) left |= l | d; else if (l > left) left = l;
                        dcsum += d == 2 ? 1 : d == 1 ? -1 : 0;
                    }
                    t->co.tx = txs; t->co.plane = pl;
                    t->co.skip_ctx = av1_txb_skip_ctx(pl, above, left, bw == w4 * 4 && bh == h4 * 4, bw * bh > 16 * w4 * h4);
                    t->co.dc_ctx = av1_dc_sign_ctx(dcsum);
                    t->co.lossless = lossless; t->co.qindex = f->base_q_idx; t->co.reduced_tx_set = f->reduced_tx_set;
                    t->co.intra_dir = m.use_filter_intra ? av1_Filter_Intra_Mode_To_Intra_Dir[m.filter_intra_mode] : m.y_mode;
                    t->co.uv_mode = m.uv_mode;
                    av1_read_coeffs(&t->sym, &t->cdf, &t->co);
                    level = t->co.cul_level; dc = t->co.dc_category;
                    t->coded_tx += t->co.eob > 0;
                    if (t->plane[0] && t->co.eob > 0) av1_tile_reconstruct(t, pl, x4 * 4, y4 * 4);
                }
                {   /* LoopfilterTxSizes */
                    int a2, b2;
                    for (a2 = 0; a2 < h4 && y4 + a2 < rows; a2++) for (b2 = 0; b2 < w4 && x4 + b2 < cols; b2++)
                        t->lf_tx[pl][(size_t)(y4 + a2) * cols + x4 + b2] = (unsigned char)txs;
                }
                {   /* BlockDecoded */
                    int mask = q->sb128 ? 31 : 15, dr = (((y4 << sy) & mask) >> sy) + 1, dc4 = (((x4 << sx) & mask) >> sx) + 1, a2, b2;
                    for (a2 = 0; a2 < h4 && dr + a2 < 35; a2++) for (b2 = 0; b2 < w4 && dc4 + b2 < 35; b2++) t->decoded[pl][dr + a2][dc4 + b2] = 1;
                }
                for (k = 0; k < w4; k++) { t->above_level[pl][x4 + k] = (unsigned char)level; t->above_dc[pl][x4 + k] = (unsigned char)dc; }
                for (k = 0; k < h4; k++) { t->left_level[pl][y4 + k] = (unsigned char)level; t->left_dc[pl][y4 + k] = (unsigned char)dc; }
            }
            if (skip) {                                       /* the whole block, including what lies outside the frame */
                int x0 = c >> sx, y0 = r >> sy, nx = ((c + bw4 - 1) >> sx) - x0 + 1, ny = ((r + bh4 - 1) >> sy) - y0 + 1;
                memset(t->above_level[pl] + x0, 0, nx); memset(t->above_dc[pl] + x0, 0, nx);
                memset(t->left_level[pl] + y0, 0, ny); memset(t->left_dc[pl] + y0, 0, ny);
            }
        }
}

/* ---- loop restoration symbols (read_lr). The values are read and range-tracked but not kept yet: no filtering happens. ----------- */
static int av1_inverse_recenter(int r, int v) { return v > 2 * r ? v : (v & 1) ? r - ((v + 1) >> 1) : r + (v >> 1); }

/* decode_signed_subexp_with_ref_bool( low, high, k, r ): a value in low .. high - 1 coded relative to r */
static int av1_read_subexp(Av1Sym *s, int low, int high, int k, int r) {
    int mx = high - low, i = 0, mk = 0, v;
    r -= low;
    for (;;) {
        int b2 = i ? k + i - 1 : k, a = 1 << b2;
        if (mx <= mk + 3 * a) {                               /* NS( mx - mk ) */
            int n = mx - mk, w = av1_floorlog2((unsigned)n) + 1, m = (1 << w) - n;
            v = (int)av1_sym_lit(s, w - 1);
            if (v >= m) v = (v << 1) - m + (int)av1_sym_lit(s, 1);
            v += mk; break;
        }
        if (!av1_sym_lit(s, 1)) { v = (int)av1_sym_lit(s, b2) + mk; break; }
        i++; mk += a;
    }
    return low + ((r << 1) <= mx ? av1_inverse_recenter(r, v) : mx - 1 - av1_inverse_recenter(mx - 1 - r, v));
}

static void av1_read_lr_unit(Av1Tiles *t, int pl) {
    int ft = t->f->lr_type[pl], type, pass, j, i;              /* 1 wiener, 2 sgrproj, 3 switchable */
    if (ft == 1) type = av1_sym_read(&t->sym, t->cdf.Use_Wiener_Cdf, 2) ? 1 : 0;
    else if (ft == 2) type = av1_sym_read(&t->sym, t->cdf.Use_Sgrproj_Cdf, 2) ? 2 : 0;
    else type = av1_sym_read(&t->sym, t->cdf.Restoration_Type_Cdf, 3);
    if (type == 1) {
        for (pass = 0; pass < 2; pass++)
            for (j = pl ? 1 : 0; j < 3; j++)
                t->ref_wiener[pl][pass][j] = av1_read_subexp(&t->sym, av1_Wiener_Taps_Min[j], av1_Wiener_Taps_Max[j] + 1,
                                                             av1_Wiener_Taps_K[j], t->ref_wiener[pl][pass][j]);
    } else if (type == 2) {
        int set = (int)av1_sym_lit(&t->sym, 4);
        for (i = 0; i < 2; i++) {
            int lo = av1_Sgrproj_Xqd_Min[i], hi = av1_Sgrproj_Xqd_Max[i], v = 0;
            if (av1_Sgr_Params[set][i * 2]) v = av1_read_subexp(&t->sym, lo, hi + 1, 4, t->ref_sgr[pl][i]);
            else if (i == 1) v = av1_clip3(lo, hi, (1 << 7) - t->ref_sgr[pl][0]);
            t->ref_sgr[pl][i] = v;
        }
    }
}

/* The restoration units that start inside the superblock at (r, c) */
static void av1_read_lr(Av1Tiles *t, int r, int c, int sb4) {
    const Av1Frame *f = t->f; int pl;
    for (pl = 0; pl < t->seq->num_planes; pl++) {
        int sx = pl ? t->seq->sx : 0, sy = pl ? t->seq->sy : 0, unit = f->lr_size[pl];
        int urows, ucols, r0, r1, c0, c1, num, den, i, j;
        if (!f->lr_type[pl]) continue;
        urows = (((f->fh + sy) >> sy) + (unit >> 1)) / unit; if (urows < 1) urows = 1;
        ucols = (((f->uw + sx) >> sx) + (unit >> 1)) / unit; if (ucols < 1) ucols = 1;
        r0 = (r * (4 >> sy) + unit - 1) / unit; r1 = ((r + sb4) * (4 >> sy) + unit - 1) / unit;
        num = 4 >> sx; den = unit;
        if (f->use_superres) { num *= f->superres_denom; den *= 8; }
        c0 = (c * num + den - 1) / den; c1 = ((c + sb4) * num + den - 1) / den;
        if (r1 > urows) r1 = urows;
        if (c1 > ucols) c1 = ucols;
        for (i = r0; i < r1; i++) for (j = c0; j < c1; j++) av1_read_lr_unit(t, pl);
    }
}

static int av1_is_smooth(int mode) { return mode >= 9 && mode <= 11; }

/* predict_intra( ) for the transform block at plane position (px, py); inner_x / inner_y: it is not the block's first column / row. */
static void av1_tile_predict(Av1Tiles *t, int pl, int r, int c, int size, int txs, int px, int py, int inner_x, int inner_y,
                             const Av1Modes *m) {
    Av1Part *p = &t->part; const Av1Seq *q = t->seq; Av1Pred a;
    int sx = pl ? q->sx : 0, sy = pl ? q->sy : 0, cols = p->mi_cols;
    int au = r - 1 >= p->row0, al = c - 1 >= p->col0, mask = q->sb128 ? 31 : 15;
    int sr = (((py << sy) >> 2) & mask) >> sy, sc = (((px << sx) >> 2) & mask) >> sx;
    int nx = av1_Tx_Width[txs] >> 2, ny = av1_Tx_Height[txs] >> 2;
    int cfl = pl && m->uv_mode == AV1_UV_CFL_PRED, smooth = 0, ar, ac;
    if (pl && q->sy && av1_Num_4x4_Blocks_High[size] == 1) au = r - 2 >= p->row0;
    if (pl && q->sx && av1_Num_4x4_Blocks_Wide[size] == 1) al = c - 2 >= p->col0;
    if (pl ? (pl && au) : au) {                              /* get_filter_type: the block above */
        ar = r - 1; ac = c;
        if (pl) { if (q->sx && !(c & 1)) ac++; if (q->sy && (r & 1)) ar--; }
        if (ar >= 0 && ac < cols) smooth |= av1_is_smooth(pl ? t->uv_mode[(size_t)ar * cols + ac] : t->y_mode[(size_t)ar * cols + ac]);
    }
    if (al) {
        ar = r; ac = c - 1;
        if (pl) { if (q->sx && (c & 1)) ac--; if (q->sy && !(r & 1)) ar++; }
        if (ar < p->mi_rows && ac >= 0) smooth |= av1_is_smooth(pl ? t->uv_mode[(size_t)ar * cols + ac] : t->y_mode[(size_t)ar * cols + ac]);
    }
    a.w = av1_Tx_Width[txs]; a.h = av1_Tx_Height[txs]; a.lw = av1_Tx_Width_Log2[txs]; a.lh = av1_Tx_Height_Log2[txs];
    a.have_left = al || inner_x; a.have_above = au || inner_y;
    a.have_above_right = t->decoded[pl][sr][sc + nx + 1];       /* [sr - 1][sc + nx] */
    a.have_below_left = t->decoded[pl][sr + ny + 1][sc];        /* [sr + ny][sc - 1] */
    a.mode = pl ? (cfl ? AV1_DC_PRED : m->uv_mode) : m->y_mode;
    a.angle_delta = pl ? m->angle_uv : m->angle_y;
    a.filter_mode = !pl && m->use_filter_intra ? m->filter_intra_mode : -1;
    a.edge_filter = q->intra_edge; a.smooth_neighbour = smooth;
    a.max_x = ((cols * 4) >> sx) - 1; a.max_y = ((p->mi_rows * 4) >> sy) - 1; a.depth = q->depth;
    av1_predict_intra(&a, t->plane[pl], t->stride[pl], px, py);
    if (cfl) av1_predict_cfl(t->plane[0], t->stride[0], t->plane[pl], t->stride[pl], px, py, a.lw, a.lh, q->sx, q->sy,
                             pl == 1 ? m->cfl_u : m->cfl_v, t->max_luma_w, t->max_luma_h, q->depth);
    if (!pl) { t->max_luma_w = px + a.w; t->max_luma_h = py + a.h; }
}

/* dequantization + inverse transform of the coefficients just read, added to the prediction */
static void av1_tile_reconstruct(Av1Tiles *t, int pl, int px, int py) {
    const Av1Frame *f = t->f; const Av1Seq *q = t->seq;
    int base = f->delta_q_present ? t->cur_q : f->base_q_idx, tab = (q->depth - 8) >> 1;
    int ddc = pl == 0 ? f->dq_ydc : pl == 1 ? f->dq_udc : f->dq_vdc, dac = pl == 0 ? 0 : pl == 1 ? f->dq_uac : f->dq_vac;
    int tx = t->co.tx, type = t->co.tx_type, lossless = f->lossless[0];
    av1_dequantize(t->co.quant, t->dq, tx, type, av1_Dc_Qlookup[tab][av1_clip3(0, 255, base + ddc)],
                   av1_Ac_Qlookup[tab][av1_clip3(0, 255, base + dac)],
                   f->using_qm && !lossless ? f->seg_qm_level[pl][0] : 15, pl > 0, q->depth);
    av1_inverse_2d(t->dq, t->res, tx, type, lossless, q->depth);
    av1_add_residual(t->plane[pl] + (size_t)py * t->stride[pl] + px, t->stride[pl], t->res, tx, type, q->depth);
}

/* Parses every tile of an intra frame. d: the buffer the frame's tile offsets refer to.
 * 1 = all tiles parsed and ended with valid padding, 0 = damaged stream or parser error, -1 = uses a tool not handled yet,
 * -2 = out of memory. */
static void av1_clear_block_decoded(Av1Tiles *t, int r, int c, int sb4) {
    int pl, x, y;
    memset(t->decoded, 0, sizeof t->decoded);
    for (pl = 0; pl < t->seq->num_planes; pl++) {
        int sx = pl ? t->seq->sx : 0, sy = pl ? t->seq->sy : 0, w = (t->part.col1 - c) >> sx, h = (t->part.row1 - r) >> sy;
        for (y = -1; y <= (sb4 >> sy); y++) for (x = -1; x <= (sb4 >> sx); x++)
            t->decoded[pl][y + 1][x + 1] = (y < 0 && x < w) || (x < 0 && y < h);
        t->decoded[pl][(sb4 >> sy) + 1][0] = 0;
    }
}

/* planes / strides: where to write the samples (each plane must cover the frame rounded up to 4x4 blocks plus 64 samples of
 * slack in both directions), or NULL to parse without producing pixels. */
static int av1_decode_frame(const unsigned char *d, const Av1Seq *q, const Av1Frame *f, Av1Tiles *t,
                            unsigned short *const *planes, const int *strides) {
    int i, pl, r, c, ok = 1, rows = f->mi_rows, cols = f->mi_cols, qctx;
    size_t n = (size_t)rows * cols, col_len = (size_t)cols + 32, row_len = (size_t)rows + 32;
    unsigned char *mem;
    if (!f->intra || f->seg_enabled || f->allow_intrabc) return -1;
    mem = (unsigned char *)MI_ALLOC(12 * n + 6 * col_len + 6 * row_len);
    if (!mem) return -2;
    memset(mem, 0, 12 * n + 6 * col_len + 6 * row_len);
    memset(t, 0, sizeof *t);
    t->seq = q; t->f = f;
    t->part.mi_sizes = mem; t->y_mode = mem + n; t->skip = mem + 2 * n; t->tx_size = mem + 3 * n; t->uv_mode = mem + 4 * n;
    for (pl = 0; pl < 3; pl++) t->lf_tx[pl] = mem + (5 + pl) * n;
    t->lf_delta = (signed char *)(mem + 8 * n);
    if (planes) for (pl = 0; pl < q->num_planes; pl++) { t->plane[pl] = planes[pl]; t->stride[pl] = strides[pl]; }
    for (pl = 0; pl < 3; pl++) {
        t->above_level[pl] = mem + 12 * n + 2 * pl * col_len; t->above_dc[pl] = t->above_level[pl] + col_len;
        t->left_level[pl] = mem + 12 * n + 6 * col_len + 2 * pl * row_len; t->left_dc[pl] = t->left_level[pl] + row_len;
    }
    qctx = f->base_q_idx <= 20 ? 0 : f->base_q_idx <= 60 ? 1 : f->base_q_idx <= 120 ? 2 : 3;
    for (i = 0; i < f->ntiles && ok == 1; i++) {
        int tr = f->tiles[i].row, tc = f->tiles[i].col, step = q->sb128 ? 32 : 16;
        Av1Part *p = &t->part;
        av1_cdf_init(&t->cdf, qctx);
        av1_sym_init(&t->sym, d + f->tiles[i].off, f->tiles[i].len, f->disable_cdf_update);
        p->sym = &t->sym; p->cdf = &t->cdf; p->block = av1_tile_block; p->user = t;
        p->mi_rows = rows; p->mi_cols = cols;
        p->row0 = f->mi_row_starts[tr]; p->row1 = f->mi_row_starts[tr + 1];
        p->col0 = f->mi_col_starts[tc]; p->col1 = f->mi_col_starts[tc + 1];
        for (pl = 0; pl < 3; pl++) {
            int j;
            for (j = 0; j < 3; j++) t->ref_wiener[pl][0][j] = t->ref_wiener[pl][1][j] = av1_Wiener_Taps_Mid[j];
            t->ref_sgr[pl][0] = av1_Sgrproj_Xqd_Mid[0]; t->ref_sgr[pl][1] = av1_Sgrproj_Xqd_Mid[1];
        }
        t->cur_q = f->base_q_idx; memset(t->delta_lf, 0, sizeof t->delta_lf);
        memset(mem + 12 * n, 0, 6 * col_len);                   /* above context */
        for (r = p->row0; r < p->row1; r += step) {
            memset(mem + 12 * n + 6 * col_len, 0, 6 * row_len); /* left context */
            for (c = p->col0; c < p->col1; c += step) {
                t->read_deltas = f->delta_q_present;
                memset(t->cdef_idx, -1, sizeof t->cdef_idx);
                av1_clear_block_decoded(t, r, c, step);
                av1_read_lr(t, r, c, step);
                av1_decode_partition(p, r, c, q->sb128 ? AV1_B128 : 12);
            }
        }
        ok = t->unsupported ? -1 : av1_sym_exit(&t->sym);
    }
    if (ok == 1 && planes) {
        Av1Lf lf;
        lf.mi_rows = rows; lf.mi_cols = cols; lf.fw = f->fw; lf.fh = f->fh; lf.sx = q->sx; lf.sy = q->sy; lf.planes = q->num_planes;
        lf.depth = q->depth; lf.sharp = f->lf_sharp; lf.delta_multi = f->delta_lf_multi; lf.delta_enabled = f->lf_delta_enabled;
        lf.intra_delta = f->lf_ref_deltas[0];
        for (i = 0; i < 4; i++) lf.level[i] = f->lf_level[i];
        for (i = 0; i < 3; i++) lf.tx[i] = t->lf_tx[i];
        lf.delta_lf = t->lf_delta;
        if (lf.level[0] || lf.level[1]) av1_deblock(&lf, planes, strides);
    }
    MI_FREE(mem);
    return ok;
}

static int av1_decode_tiles(const unsigned char *d, const Av1Seq *q, const Av1Frame *f, Av1Tiles *t) {
    return av1_decode_frame(d, q, f, t, 0, 0);
}

#endif
