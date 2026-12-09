/* SPDX-License-Identifier: GPL-3.0-only */
/* MiniWebEngine AV1, stage 2a (v0.15-g): OBU walking, the sequence header, the uncompressed frame header of intra frames, and the
 * tile layout (tile sizes and the byte range of every tile). Written from the AV1 Bitstream & Decoding Process Specification of the
 * Alliance for Open Media (sections 5.3 - 5.11, 7.12.2; see NOTICE.md). Only what a still picture needs is handled: key frames and
 * intra-only frames; inter frames, show_existing_frame, scalability beyond operating point 0 are reported as unsupported.
 * The tile data itself (symbol decoder, block parsing, reconstruction) is the next stage. Needs mu8 from mwe_img.h. */
#ifndef MWE_AV1_H
#define MWE_AV1_H

#include "mwe_av1tab.h"      /* constant tables of the specification (generated) and the Av1Cdf context set */

#define AV1_KEY_FRAME 0
#define AV1_INTER_FRAME 1
#define AV1_INTRA_ONLY_FRAME 2
#define AV1_SWITCH_FRAME 3
#define AV1_MAX_TILES 4096
#define AV1_PRIMARY_REF_NONE 7

/* ---- bit reader: f(n), su(n), ns(n), uvlc(), le(n), leb128() ---- */
typedef struct { const mu8 *d; int n, p, err; } Av1Br;
static unsigned av1_f(Av1Br *b, int cnt) {
    unsigned v = 0;
    while (cnt-- > 0) {
        if ((b->p >> 3) >= b->n) { b->err = 1; return v << (cnt + 1); }
        v = v << 1 | (unsigned)((b->d[b->p >> 3] >> (7 - (b->p & 7))) & 1);
        b->p++;
    }
    return v;
}
static int av1_su(Av1Br *b, int n) { int v = (int)av1_f(b, n), m = 1 << (n - 1); return (v & m) ? v - 2 * m : v; }
static unsigned av1_ns(Av1Br *b, unsigned n) {
    int w = 0; unsigned x = n, m, v;
    while (x) { w++; x >>= 1; }
    m = (1u << w) - n;
    v = av1_f(b, w - 1);
    if (v < m) return v;
    return (v << 1) - m + av1_f(b, 1);
}
static unsigned av1_uvlc(Av1Br *b) {
    int lz = 0; unsigned v;
    while (!b->err && !av1_f(b, 1)) { if (++lz >= 32) return 0xffffffffu; }
    if (lz >= 32) return 0xffffffffu;
    v = av1_f(b, lz);
    return v + (1u << lz) - 1;
}
static void av1_align(Av1Br *b) { b->p = (b->p + 7) & ~7; }

/* ---- sequence header (5.5) ---- */
typedef struct {
    int profile, still, reduced;
    int timing_info, equal_picture_interval, decoder_model_info, buffer_delay_length, buffer_removal_time_length, frame_presentation_time_length;
    int op_cnt, op_idc[32], op_model[32];
    int frame_width_bits, frame_height_bits, max_w, max_h;
    int frame_id_numbers, delta_frame_id_len, additional_frame_id_len;
    int sb128, filter_intra, intra_edge, interintra, masked_compound, warped_motion, dual_filter, order_hint, jnt_comp, ref_frame_mvs;
    int force_sct, force_integer_mv, order_hint_bits;       /* force_*: 2 = the frame header chooses */
    int superres, cdef, restoration;
    int depth, mono, cr, tc, mc, range, sx, sy, csp, separate_uv_delta_q, film_grain;
    int num_planes;
} Av1Seq;

static int av1_seq(const mu8 *d, int n, Av1Seq *s) {
    Av1Br b; int i, idisp = 0, idnum, high, twelve = 0, desc;
    b.d = d; b.n = n; b.p = 0; b.err = 0;
    for (i = 0; i < (int)sizeof(*s); i++) ((mu8 *)s)[i] = 0;
    s->profile = (int)av1_f(&b, 3);
    s->still = (int)av1_f(&b, 1);
    s->reduced = (int)av1_f(&b, 1);
    if (s->profile > 2) return 0;
    s->op_cnt = 1;
    if (s->reduced) { av1_f(&b, 5); s->force_sct = 2; s->force_integer_mv = 2; }
    else {
        s->timing_info = (int)av1_f(&b, 1);
        if (s->timing_info) {
            av1_f(&b, 32); av1_f(&b, 32);
            s->equal_picture_interval = (int)av1_f(&b, 1);
            if (s->equal_picture_interval) av1_uvlc(&b);
            s->decoder_model_info = (int)av1_f(&b, 1);
            if (s->decoder_model_info) {
                s->buffer_delay_length = (int)av1_f(&b, 5) + 1; av1_f(&b, 32);
                s->buffer_removal_time_length = (int)av1_f(&b, 5) + 1;
                s->frame_presentation_time_length = (int)av1_f(&b, 5) + 1;
            }
        }
        idisp = (int)av1_f(&b, 1);
        s->op_cnt = (int)av1_f(&b, 5) + 1;
        for (i = 0; i < s->op_cnt && !b.err; i++) {
            int lvl;
            s->op_idc[i] = (int)av1_f(&b, 12);
            lvl = (int)av1_f(&b, 5);
            if (lvl > 7) av1_f(&b, 1);
            if (s->decoder_model_info) {
                s->op_model[i] = (int)av1_f(&b, 1);
                if (s->op_model[i]) { av1_f(&b, s->buffer_delay_length); av1_f(&b, s->buffer_delay_length); av1_f(&b, 1); }
            }
            if (idisp && av1_f(&b, 1)) av1_f(&b, 4);
        }
    }
    s->frame_width_bits = (int)av1_f(&b, 4) + 1; s->frame_height_bits = (int)av1_f(&b, 4) + 1;
    s->max_w = (int)av1_f(&b, s->frame_width_bits) + 1; s->max_h = (int)av1_f(&b, s->frame_height_bits) + 1;
    idnum = s->reduced ? 0 : (int)av1_f(&b, 1);
    s->frame_id_numbers = idnum;
    if (idnum) { s->delta_frame_id_len = (int)av1_f(&b, 4) + 2; s->additional_frame_id_len = (int)av1_f(&b, 3) + 1; }
    s->sb128 = (int)av1_f(&b, 1); s->filter_intra = (int)av1_f(&b, 1); s->intra_edge = (int)av1_f(&b, 1);
    if (!s->reduced) {
        s->interintra = (int)av1_f(&b, 1); s->masked_compound = (int)av1_f(&b, 1); s->warped_motion = (int)av1_f(&b, 1); s->dual_filter = (int)av1_f(&b, 1);
        s->order_hint = (int)av1_f(&b, 1);
        if (s->order_hint) { s->jnt_comp = (int)av1_f(&b, 1); s->ref_frame_mvs = (int)av1_f(&b, 1); }
        s->force_sct = av1_f(&b, 1) ? 2 : (int)av1_f(&b, 1);
        if (s->force_sct > 0) s->force_integer_mv = av1_f(&b, 1) ? 2 : (int)av1_f(&b, 1);
        else s->force_integer_mv = 2;
        if (s->order_hint) s->order_hint_bits = (int)av1_f(&b, 3) + 1;
    }
    s->superres = (int)av1_f(&b, 1); s->cdef = (int)av1_f(&b, 1); s->restoration = (int)av1_f(&b, 1);
    high = (int)av1_f(&b, 1);
    if (s->profile == 2 && high) { twelve = (int)av1_f(&b, 1); s->depth = twelve ? 12 : 10; } else s->depth = high ? 10 : 8;
    s->mono = s->profile == 1 ? 0 : (int)av1_f(&b, 1);
    desc = (int)av1_f(&b, 1);
    if (desc) { s->cr = (int)av1_f(&b, 8); s->tc = (int)av1_f(&b, 8); s->mc = (int)av1_f(&b, 8); } else { s->cr = 2; s->tc = 2; s->mc = 2; }
    if (s->mono) { s->range = (int)av1_f(&b, 1); s->sx = s->sy = 1; s->separate_uv_delta_q = 0; }
    else {
        if (s->cr == 1 && s->tc == 13 && s->mc == 0) { s->range = 1; s->sx = s->sy = 0; }
        else {
            s->range = (int)av1_f(&b, 1);
            if (s->profile == 0) s->sx = s->sy = 1;
            else if (s->profile == 1) s->sx = s->sy = 0;
            else if (s->depth == 12) { s->sx = (int)av1_f(&b, 1); s->sy = s->sx ? (int)av1_f(&b, 1) : 0; }
            else { s->sx = 1; s->sy = 0; }
            if (s->sx && s->sy) s->csp = (int)av1_f(&b, 2);
        }
        s->separate_uv_delta_q = (int)av1_f(&b, 1);
    }
    s->film_grain = (int)av1_f(&b, 1);
    s->num_planes = s->mono ? 1 : 3;
    return !b.err;
}

/* ---- frame header (5.9) ---- */
typedef struct { int apply, seed, update, ny, py[16], sy[16], chroma_from_luma, ncb, pcb[16], scb[16], ncr, pcr[16], scr[16], scaling, lag, ay[24], acb[25], acr[25],
                 ar_shift, gscale_shift, cb_mult, cb_luma, cb_off, cr_mult, cr_luma, cr_off, overlap, clip; } Av1Grain;
typedef struct { int off, len, row, col; } Av1Tile;
typedef struct {
    int show_existing, frame_type, show_frame, showable, error_res, intra, disable_cdf_update, allow_sct, force_integer_mv, size_override;
    int order_hint, primary_ref, refresh, allow_intrabc, disable_frame_end_update_cdf, reduced_tx_set, tx_mode;
    int fw, fh, uw, rw, rh, use_superres, superres_denom, mi_cols, mi_rows;
    int tile_cols, tile_rows, tile_cols_log2, tile_rows_log2, mi_col_starts[65], mi_row_starts[65], ctx_update_tile_id, tile_size_bytes;
    int base_q_idx, dq_ydc, dq_udc, dq_uac, dq_vdc, dq_vac, using_qm, qm_y, qm_u, qm_v;
    int seg_enabled, seg_update_map, seg_temporal_update, seg_update_data, feat_on[8][8], feat_val[8][8], seg_id_pre_skip, last_active_seg;
    int delta_q_present, delta_q_res, delta_lf_present, delta_lf_res, delta_lf_multi;
    int coded_lossless, all_lossless, lossless[8], seg_qm_level[3][8];
    int lf_level[4], lf_sharp, lf_delta_enabled, lf_delta_update, lf_ref_deltas[8], lf_mode_deltas[2];
    int cdef_damping, cdef_bits, cdef_y_pri[8], cdef_y_sec[8], cdef_uv_pri[8], cdef_uv_sec[8];
    int lr_type[3], uses_lr, lr_size[3];      /* lr_type: 0 none, 1 wiener, 2 sgrproj, 3 switchable */
    Av1Grain grain;
    int hdr_bytes;                            /* size of the header incl. byte alignment (frame OBU) */
    int ntiles;
    Av1Tile tiles[AV1_MAX_TILES];
} Av1Frame;

static int av1_tile_log2(int blk, int target) { int k = 0; while ((blk << k) < target) k++; return k; }
static int av1_clip3(int lo, int hi, int v) { return v < lo ? lo : v > hi ? hi : v; }
static int av1_seg_active(const Av1Frame *f, int seg, int feature) { return f->seg_enabled && f->feat_on[seg][feature]; }
static int av1_qindex(const Av1Frame *f, int ignore_delta, int seg, int cur_q) {   /* 7.12.2 get_qindex */
    if (av1_seg_active(f, seg, 0)) {
        int q = f->base_q_idx + f->feat_val[seg][0];
        if (!ignore_delta && f->delta_q_present) q = cur_q + f->feat_val[seg][0];
        return av1_clip3(0, 255, q);
    }
    if (!ignore_delta && f->delta_q_present) return cur_q;
    return f->base_q_idx;
}
static int av1_delta_q(Av1Br *b) { return av1_f(b, 1) ? av1_su(b, 7) : 0; }

static void av1_frame_size(Av1Br *b, const Av1Seq *s, Av1Frame *f) {
    int up;
    if (f->size_override) { f->fw = (int)av1_f(b, s->frame_width_bits) + 1; f->fh = (int)av1_f(b, s->frame_height_bits) + 1; }
    else { f->fw = s->max_w; f->fh = s->max_h; }
    /* superres_params */
    f->use_superres = s->superres ? (int)av1_f(b, 1) : 0;
    f->superres_denom = f->use_superres ? (int)av1_f(b, 3) + 9 : 8;
    up = f->fw;
    f->uw = up;
    f->fw = (up * 8 + f->superres_denom / 2) / f->superres_denom;
    f->mi_cols = 2 * ((f->fw + 7) >> 3); f->mi_rows = 2 * ((f->fh + 7) >> 3);
}
static void av1_render_size(Av1Br *b, Av1Frame *f) {
    if (av1_f(b, 1)) { f->rw = (int)av1_f(b, 16) + 1; f->rh = (int)av1_f(b, 16) + 1; } else { f->rw = f->uw; f->rh = f->fh; }
}

/* uncompressed_header( ) for key frames and intra-only frames. 1 = parsed, 0 = damaged, -1 = valid but not supported here. */
static int av1_frame_header(Av1Br *b, const Av1Seq *s, int tid, int sid, Av1Frame *f) {
    int i, j, id_len = 0, order_hint_bits = s->order_hint_bits, all_frames = 255, sb_cols, sb_rows, sb_shift, np = s->num_planes;
    for (i = 0; i < (int)sizeof(*f); i++) ((mu8 *)f)[i] = 0;
    if (s->frame_id_numbers) id_len = s->additional_frame_id_len + s->delta_frame_id_len;   /* (additional_minus_1 + 1) + (delta_minus_2 + 2) = the spec's idLen */
    if (s->reduced) { f->frame_type = AV1_KEY_FRAME; f->intra = 1; f->show_frame = 1; }
    else {
        f->show_existing = (int)av1_f(b, 1);
        if (f->show_existing) return -1;
        f->frame_type = (int)av1_f(b, 2);
        f->intra = f->frame_type == AV1_INTRA_ONLY_FRAME || f->frame_type == AV1_KEY_FRAME;
        f->show_frame = (int)av1_f(b, 1);
        if (f->show_frame && s->decoder_model_info && !s->equal_picture_interval) av1_f(b, s->frame_presentation_time_length);
        if (f->show_frame) f->showable = f->frame_type != AV1_KEY_FRAME; else f->showable = (int)av1_f(b, 1);
        if (f->frame_type == AV1_SWITCH_FRAME || (f->frame_type == AV1_KEY_FRAME && f->show_frame)) f->error_res = 1; else f->error_res = (int)av1_f(b, 1);
    }
    if (!f->intra) return -1;
    f->disable_cdf_update = (int)av1_f(b, 1);
    f->allow_sct = s->force_sct == 2 ? (int)av1_f(b, 1) : s->force_sct;
    if (f->allow_sct) f->force_integer_mv = s->force_integer_mv == 2 ? (int)av1_f(b, 1) : s->force_integer_mv;
    if (f->intra) f->force_integer_mv = 1;
    if (s->frame_id_numbers) av1_f(b, id_len);             /* current_frame_id */
    if (f->frame_type == AV1_SWITCH_FRAME) f->size_override = 1;
    else if (s->reduced) f->size_override = 0;
    else f->size_override = (int)av1_f(b, 1);
    f->order_hint = (int)av1_f(b, order_hint_bits);
    f->primary_ref = AV1_PRIMARY_REF_NONE;                 /* intra frames have no primary reference */
    if (s->decoder_model_info) {
        if (av1_f(b, 1)) {                                 /* buffer_removal_time_present_flag */
            for (i = 0; i < s->op_cnt; i++) if (s->op_model[i]) {
                int idc = s->op_idc[i], in_t = (idc >> tid) & 1, in_s = (idc >> (sid + 8)) & 1;
                if (idc == 0 || (in_t && in_s)) av1_f(b, s->buffer_removal_time_length);
            }
        }
    }
    if (f->frame_type == AV1_SWITCH_FRAME || (f->frame_type == AV1_KEY_FRAME && f->show_frame)) f->refresh = all_frames; else f->refresh = (int)av1_f(b, 8);
    if (f->refresh != all_frames && f->error_res && s->order_hint) for (i = 0; i < 8; i++) av1_f(b, order_hint_bits);   /* ref_order_hint[i] */
    av1_frame_size(b, s, f);
    av1_render_size(b, f);
    if (f->allow_sct && f->uw == f->fw) f->allow_intrabc = (int)av1_f(b, 1);
    if (s->reduced || f->disable_cdf_update) f->disable_frame_end_update_cdf = 1; else f->disable_frame_end_update_cdf = (int)av1_f(b, 1);
    /* tile_info( ) */
    sb_cols = s->sb128 ? ((f->mi_cols + 31) >> 5) : ((f->mi_cols + 15) >> 4);
    sb_rows = s->sb128 ? ((f->mi_rows + 31) >> 5) : ((f->mi_rows + 15) >> 4);
    sb_shift = s->sb128 ? 5 : 4;
    {
        int sb_size = sb_shift + 2, max_tw_sb = 4096 >> sb_size, max_ta_sb = (4096 * 2304) >> (2 * sb_size);
        int min_log2_cols = av1_tile_log2(max_tw_sb, sb_cols), max_log2_cols = av1_tile_log2(1, sb_cols < 64 ? sb_cols : 64), max_log2_rows = av1_tile_log2(1, sb_rows < 64 ? sb_rows : 64);
        int min_log2_tiles = av1_tile_log2(max_ta_sb, sb_rows * sb_cols), start;
        if (min_log2_cols > min_log2_tiles) min_log2_tiles = min_log2_cols;
        if (av1_f(b, 1)) {                                 /* uniform_tile_spacing_flag */
            int tw, th, min_log2_rows;
            f->tile_cols_log2 = min_log2_cols;
            while (f->tile_cols_log2 < max_log2_cols) { if (av1_f(b, 1)) f->tile_cols_log2++; else break; }
            tw = (sb_cols + (1 << f->tile_cols_log2) - 1) >> f->tile_cols_log2;
            for (i = 0, start = 0; start < sb_cols; start += tw, i++) f->mi_col_starts[i] = start << sb_shift;
            f->mi_col_starts[i] = f->mi_cols; f->tile_cols = i;
            min_log2_rows = min_log2_tiles - f->tile_cols_log2; if (min_log2_rows < 0) min_log2_rows = 0;
            f->tile_rows_log2 = min_log2_rows;
            while (f->tile_rows_log2 < max_log2_rows) { if (av1_f(b, 1)) f->tile_rows_log2++; else break; }
            th = (sb_rows + (1 << f->tile_rows_log2) - 1) >> f->tile_rows_log2;
            for (i = 0, start = 0; start < sb_rows; start += th, i++) f->mi_row_starts[i] = start << sb_shift;
            f->mi_row_starts[i] = f->mi_rows; f->tile_rows = i;
        } else {
            int widest = 0, max_tile_area, max_th;
            for (i = 0, start = 0; start < sb_cols; i++) {
                int mw = sb_cols - start < max_tw_sb ? sb_cols - start : max_tw_sb, sz;
                if (i >= 64) return 0;
                f->mi_col_starts[i] = start << sb_shift;
                sz = (int)av1_ns(b, (unsigned)mw) + 1;
                if (sz > widest) widest = sz;
                start += sz;
            }
            f->mi_col_starts[i] = f->mi_cols; f->tile_cols = i;
            f->tile_cols_log2 = av1_tile_log2(1, f->tile_cols);
            max_tile_area = min_log2_tiles > 0 ? (sb_rows * sb_cols) >> (min_log2_tiles + 1) : sb_rows * sb_cols;
            max_th = max_tile_area / widest; if (max_th < 1) max_th = 1;
            for (i = 0, start = 0; start < sb_rows; i++) {
                int mh = sb_rows - start < max_th ? sb_rows - start : max_th;
                if (i >= 64) return 0;
                f->mi_row_starts[i] = start << sb_shift;
                start += (int)av1_ns(b, (unsigned)mh) + 1;
            }
            f->mi_row_starts[i] = f->mi_rows; f->tile_rows = i;
            f->tile_rows_log2 = av1_tile_log2(1, f->tile_rows);
        }
        if (f->tile_cols_log2 > 0 || f->tile_rows_log2 > 0) { f->ctx_update_tile_id = (int)av1_f(b, f->tile_rows_log2 + f->tile_cols_log2); f->tile_size_bytes = (int)av1_f(b, 2) + 1; }
        if (f->tile_cols > 64 || f->tile_rows > 64) return 0;
    }
    /* quantization_params( ) */
    f->base_q_idx = (int)av1_f(b, 8);
    f->dq_ydc = av1_delta_q(b);
    if (np > 1) {
        int diff = s->separate_uv_delta_q ? (int)av1_f(b, 1) : 0;
        f->dq_udc = av1_delta_q(b); f->dq_uac = av1_delta_q(b);
        if (diff) { f->dq_vdc = av1_delta_q(b); f->dq_vac = av1_delta_q(b); } else { f->dq_vdc = f->dq_udc; f->dq_vac = f->dq_uac; }
    }
    f->using_qm = (int)av1_f(b, 1);
    if (f->using_qm) { f->qm_y = (int)av1_f(b, 4); f->qm_u = (int)av1_f(b, 4); f->qm_v = s->separate_uv_delta_q ? (int)av1_f(b, 4) : f->qm_u; }
    /* segmentation_params( ) */
    f->seg_enabled = (int)av1_f(b, 1);
    if (f->seg_enabled) {
        static const int bits[8] = { 8, 6, 6, 6, 6, 3, 0, 0 }, sgn[8] = { 1, 1, 1, 1, 1, 0, 0, 0 }, mx[8] = { 255, 63, 63, 63, 63, 7, 0, 0 };
        f->seg_update_map = 1; f->seg_temporal_update = 0; f->seg_update_data = 1;      /* primary_ref_frame is none */
        for (i = 0; i < 8; i++) for (j = 0; j < 8; j++) {
            int on = (int)av1_f(b, 1), v = 0;
            f->feat_on[i][j] = on;
            if (on) {
                if (sgn[j]) v = av1_clip3(-mx[j], mx[j], av1_su(b, 1 + bits[j])); else v = av1_clip3(0, mx[j], (int)av1_f(b, bits[j]));
            }
            f->feat_val[i][j] = v;
        }
    }
    for (i = 0; i < 8; i++) for (j = 0; j < 8; j++) if (f->feat_on[i][j]) { f->last_active_seg = i; if (j >= 5) f->seg_id_pre_skip = 1; }
    /* delta_q_params( ), delta_lf_params( ) */
    if (f->base_q_idx > 0) f->delta_q_present = (int)av1_f(b, 1);
    if (f->delta_q_present) f->delta_q_res = (int)av1_f(b, 2);
    if (f->delta_q_present) {
        if (!f->allow_intrabc) f->delta_lf_present = (int)av1_f(b, 1);
        if (f->delta_lf_present) { f->delta_lf_res = (int)av1_f(b, 2); f->delta_lf_multi = (int)av1_f(b, 1); }
    }
    f->coded_lossless = 1;
    for (i = 0; i < 8; i++) {
        int q = av1_qindex(f, 1, i, f->base_q_idx);
        f->lossless[i] = q == 0 && f->dq_ydc == 0 && f->dq_uac == 0 && f->dq_udc == 0 && f->dq_vac == 0 && f->dq_vdc == 0;
        if (!f->lossless[i]) f->coded_lossless = 0;
        if (f->using_qm) {
            f->seg_qm_level[0][i] = f->lossless[i] ? 15 : f->qm_y; f->seg_qm_level[1][i] = f->lossless[i] ? 15 : f->qm_u; f->seg_qm_level[2][i] = f->lossless[i] ? 15 : f->qm_v;
        }
    }
    f->all_lossless = f->coded_lossless && f->fw == f->uw;
    /* loop_filter_params( ) */
    f->lf_ref_deltas[0] = 1; f->lf_ref_deltas[1] = 0; f->lf_ref_deltas[2] = 0; f->lf_ref_deltas[3] = 0; f->lf_ref_deltas[4] = -1; f->lf_ref_deltas[5] = 0; f->lf_ref_deltas[6] = -1; f->lf_ref_deltas[7] = -1;
    /* (index: INTRA 0, LAST 1, LAST2 2, LAST3 3, GOLDEN 4, BWDREF 5, ALTREF2 6, ALTREF 7) */
    if (!(f->coded_lossless || f->allow_intrabc)) {
        f->lf_level[0] = (int)av1_f(b, 6); f->lf_level[1] = (int)av1_f(b, 6);
        if (np > 1 && (f->lf_level[0] || f->lf_level[1])) { f->lf_level[2] = (int)av1_f(b, 6); f->lf_level[3] = (int)av1_f(b, 6); }
        f->lf_sharp = (int)av1_f(b, 3);
        f->lf_delta_enabled = (int)av1_f(b, 1);
        if (f->lf_delta_enabled) {
            f->lf_delta_update = (int)av1_f(b, 1);
            if (f->lf_delta_update) {
                for (i = 0; i < 8; i++) if (av1_f(b, 1)) f->lf_ref_deltas[i] = av1_su(b, 7);
                for (i = 0; i < 2; i++) if (av1_f(b, 1)) f->lf_mode_deltas[i] = av1_su(b, 7);
            }
        }
    }
    /* cdef_params( ) */
    f->cdef_damping = 3;
    if (!(f->coded_lossless || f->allow_intrabc || !s->cdef)) {
        f->cdef_damping = (int)av1_f(b, 2) + 3;
        f->cdef_bits = (int)av1_f(b, 2);
        for (i = 0; i < (1 << f->cdef_bits); i++) {
            f->cdef_y_pri[i] = (int)av1_f(b, 4); f->cdef_y_sec[i] = (int)av1_f(b, 2); if (f->cdef_y_sec[i] == 3) f->cdef_y_sec[i]++;
            if (np > 1) { f->cdef_uv_pri[i] = (int)av1_f(b, 4); f->cdef_uv_sec[i] = (int)av1_f(b, 2); if (f->cdef_uv_sec[i] == 3) f->cdef_uv_sec[i]++; }
        }
    }
    /* lr_params( ) */
    if (!(f->all_lossless || f->allow_intrabc || !s->restoration)) {
        static const int remap[4] = { 0, 3, 1, 2 };
        int chroma = 0;
        for (i = 0; i < np; i++) {
            f->lr_type[i] = remap[av1_f(b, 2)];
            if (f->lr_type[i]) { f->uses_lr = 1; if (i > 0) chroma = 1; }
        }
        if (f->uses_lr) {
            int shift, uv = 0;
            if (s->sb128) shift = (int)av1_f(b, 1) + 1;
            else { shift = (int)av1_f(b, 1); if (shift) shift += (int)av1_f(b, 1); }
            f->lr_size[0] = 256 >> (2 - shift);
            if (s->sx && s->sy && chroma) uv = (int)av1_f(b, 1);
            f->lr_size[1] = f->lr_size[2] = f->lr_size[0] >> uv;
        }
    }
    /* read_tx_mode( ), then the intra-only tail of the header */
    if (f->coded_lossless) f->tx_mode = 0; else f->tx_mode = av1_f(b, 1) ? 2 : 1;
    f->reduced_tx_set = (int)av1_f(b, 1);
    /* frame_reference_mode, skip_mode_params, allow_warped_motion and global_motion_params read nothing for intra frames */
    /* film_grain_params( ) */
    if (s->film_grain && (f->show_frame || f->showable)) {
        Av1Grain *g = &f->grain;
        g->apply = (int)av1_f(b, 1);
        if (g->apply) {
            g->seed = (int)av1_f(b, 16); g->update = 1;
            g->ny = (int)av1_f(b, 4);
            if (g->ny > 14) return 0;
            for (i = 0; i < g->ny; i++) { g->py[i] = (int)av1_f(b, 8); g->sy[i] = (int)av1_f(b, 8); }
            g->chroma_from_luma = s->mono ? 0 : (int)av1_f(b, 1);
            if (s->mono || g->chroma_from_luma || (s->sx == 1 && s->sy == 1 && g->ny == 0)) { g->ncb = g->ncr = 0; }
            else {
                g->ncb = (int)av1_f(b, 4); if (g->ncb > 10) return 0;
                for (i = 0; i < g->ncb; i++) { g->pcb[i] = (int)av1_f(b, 8); g->scb[i] = (int)av1_f(b, 8); }
                g->ncr = (int)av1_f(b, 4); if (g->ncr > 10) return 0;
                for (i = 0; i < g->ncr; i++) { g->pcr[i] = (int)av1_f(b, 8); g->scr[i] = (int)av1_f(b, 8); }
            }
            g->scaling = (int)av1_f(b, 2) + 8;
            g->lag = (int)av1_f(b, 2);
            {
                int npl = 2 * g->lag * (g->lag + 1), npc = g->ny ? npl + 1 : npl;
                if (g->ny) for (i = 0; i < npl; i++) g->ay[i] = (int)av1_f(b, 8) - 128;
                if (g->chroma_from_luma || g->ncb) for (i = 0; i < npc; i++) g->acb[i] = (int)av1_f(b, 8) - 128;
                if (g->chroma_from_luma || g->ncr) for (i = 0; i < npc; i++) g->acr[i] = (int)av1_f(b, 8) - 128;
            }
            g->ar_shift = (int)av1_f(b, 2) + 6;
            g->gscale_shift = (int)av1_f(b, 2);
            if (g->ncb) { g->cb_mult = (int)av1_f(b, 8); g->cb_luma = (int)av1_f(b, 8); g->cb_off = (int)av1_f(b, 9); }
            if (g->ncr) { g->cr_mult = (int)av1_f(b, 8); g->cr_luma = (int)av1_f(b, 8); g->cr_off = (int)av1_f(b, 9); }
            g->overlap = (int)av1_f(b, 1); g->clip = (int)av1_f(b, 1);
        }
    }
    return !b->err;
}


/* ---- symbol decoder (8.2 / 9.3): init_symbol, read_symbol, read_bool, read_literal, exit_symbol ---- */
typedef struct {
    const mu8 *d; int n;          /* the tile's bytes */
    int pos;                      /* bit position of the next unread bit */
    int maxbits;                  /* SymbolMaxBits */
    unsigned val, rng;            /* SymbolValue, SymbolRange */
    int noupdate;                 /* disable_cdf_update */
} Av1Sym;
static unsigned av1_sym_get(Av1Sym *s, int cnt) {          /* f(cnt) for cnt <= 16; the caller never reads past the tile (maxbits) */
    unsigned v = 0;
    while (cnt > 0) {
        int byte = s->pos >> 3, off = s->pos & 7, take = 8 - off, k;
        unsigned b = byte < s->n ? s->d[byte] : 0;
        if (take > cnt) take = cnt;
        k = (int)((b >> (8 - off - take)) & ((1u << take) - 1));
        v = v << take | (unsigned)k;
        s->pos += take; cnt -= take;
    }
    return v;
}
static void av1_sym_init(Av1Sym *s, const mu8 *d, int sz, int disable_update) {
    int nb = sz * 8 < 15 ? sz * 8 : 15; unsigned buf, padded;
    s->d = d; s->n = sz; s->pos = 0; s->noupdate = disable_update;
    buf = av1_sym_get(s, nb);
    padded = buf << (15 - nb);
    s->val = ((1u << 15) - 1) ^ padded;
    s->rng = 1u << 15;
    s->maxbits = 8 * sz - 15;
}
static int av1_floorlog2(unsigned x) { int r = 0; while (x > 1) { x >>= 1; r++; } return r; }
/* cdf has N + 1 entries: N cumulative values (the last is 32768) and the adaptation counter */
static int av1_sym_read(Av1Sym *s, unsigned short *cdf, int N) {
    unsigned cur = s->rng, prev; int symbol = -1, bits, nb;
    do {
        unsigned f;
        symbol++;
        prev = cur;
        f = (1u << 15) - cdf[symbol];
        cur = (((s->rng >> 8) * (f >> 6)) >> 1) + 4u * (unsigned)(N - symbol - 1);
    } while (s->val < cur);
    s->rng = prev - cur;
    s->val -= cur;
    bits = 15 - av1_floorlog2(s->rng);
    s->rng <<= bits;
    nb = s->maxbits > 0 ? (bits < s->maxbits ? bits : s->maxbits) : 0;
    if (bits > 0) {
        unsigned nd = av1_sym_get(s, nb), padded = nd << (bits - nb);
        s->val = padded ^ (((s->val + 1) << bits) - 1);
        s->maxbits -= bits;
    }
    if (!s->noupdate) {
        int rate = 3 + (cdf[N] > 15) + (cdf[N] > 31) + (av1_floorlog2((unsigned)N) < 2 ? av1_floorlog2((unsigned)N) : 2), i;
        unsigned tmp = 0;
        for (i = 0; i < N - 1; i++) {
            if (i == symbol) tmp = 1u << 15;
            if (tmp < cdf[i]) cdf[i] = (unsigned short)(cdf[i] - ((cdf[i] - tmp) >> rate));
            else cdf[i] = (unsigned short)(cdf[i] + ((tmp - cdf[i]) >> rate));
        }
        cdf[N] += cdf[N] < 32;
    }
    return symbol;
}
static int av1_sym_bool(Av1Sym *s) {
    unsigned short cdf[3]; int noupd = s->noupdate, r;
    cdf[0] = 1 << 14; cdf[1] = 1 << 15; cdf[2] = 0;
    s->noupdate = 1; r = av1_sym_read(s, cdf, 2); s->noupdate = noupd;
    return r;
}
static unsigned av1_sym_lit(Av1Sym *s, int n) { unsigned x = 0; while (n-- > 0) x = 2 * x + (unsigned)av1_sym_bool(s); return x; }
/* exit_symbol( ): 1 if the tile ended the way a conforming stream does (the padding rules of 8.2.4), 0 otherwise */
static int av1_sym_exit(Av1Sym *s) {
    int trailing, end, x;
    if (s->maxbits < -14) return 0;
    trailing = s->pos - (15 < s->maxbits + 15 ? 15 : s->maxbits + 15);
    end = s->pos + (s->maxbits > 0 ? s->maxbits : 0);
    if (trailing < 0 || end > s->n * 8) return 0;
    if (!((s->d[trailing >> 3] >> (7 - (trailing & 7))) & 1)) return 0;
    for (x = trailing + 1; x < end; x++) if ((s->d[x >> 3] >> (7 - (x & 7))) & 1) return 0;
    return 1;
}

/* ---- the OBU walk: finds the sequence header and the first frame (header + tile data) of a temporal unit ---- */
typedef struct { int type, tid, sid, off, len; } Av1Obu;
static int av1_next_obu(const mu8 *d, int n, int *pos, Av1Obu *o) {
    int p = *pos, q, ext, has, k;
    unsigned long long v = 0;
    if (p >= n || (d[p] & 0x80)) return 0;
    o->type = (d[p] >> 3) & 15; ext = (d[p] >> 2) & 1; has = (d[p] >> 1) & 1;
    q = p + 1;
    o->tid = o->sid = 0;
    if (ext) { if (q >= n) return 0; o->tid = d[q] >> 5; o->sid = (d[q] >> 3) & 3; q++; }
    if (has) {
        for (k = 0; k < 8; k++) { if (q >= n) return 0; v |= (unsigned long long)(d[q] & 0x7f) << (7 * k); if (!(d[q++] & 0x80)) break; }
        if (v > (unsigned long long)(n - q)) return 0;
        o->len = (int)v;
    } else o->len = n - q;
    o->off = q; *pos = q + o->len;
    return 1;
}

/* tile_group_obu( ): records the tiles of one group */
static int av1_tile_group(const mu8 *d, int off, int sz, const Av1Frame *hf, Av1Frame *f) {
    Av1Br b; int nt = hf->tile_cols * hf->tile_rows, start = 0, end = nt - 1, p, t, hb, flag = 0;
    b.d = d + off; b.n = sz; b.p = 0; b.err = 0;
    if (nt > 1) flag = (int)av1_f(&b, 1);
    if (nt > 1 && flag) { int bits = hf->tile_cols_log2 + hf->tile_rows_log2; start = (int)av1_f(&b, bits); end = (int)av1_f(&b, bits); }
    av1_align(&b);
    if (b.err || start > end || end >= nt) return 0;
    hb = b.p >> 3; p = hb; sz -= hb;
    for (t = start; t <= end; t++) {
        int tsz;
        if (t == end) tsz = sz;
        else {
            int k; unsigned v = 0;
            if (sz < hf->tile_size_bytes) return 0;
            for (k = 0; k < hf->tile_size_bytes; k++) v |= (unsigned)d[off + p + k] << (8 * k);
            p += hf->tile_size_bytes; sz -= hf->tile_size_bytes;
            tsz = (int)v + 1;
        }
        if (tsz < 1 || tsz > sz) return 0;
        if (f->ntiles >= AV1_MAX_TILES) return 0;
        f->tiles[f->ntiles].off = off + p; f->tiles[f->ntiles].len = tsz; f->tiles[f->ntiles].row = t / hf->tile_cols; f->tiles[f->ntiles].col = t % hf->tile_cols;
        f->ntiles++;
        p += tsz; sz -= tsz;
    }
    return 1;
}

/* Parses an AV1 image item: sequence header, the frame header and all tile groups of the first shown frame.
 * 1 = ok; 0 = damaged; -1 = valid but beyond what is supported (inter frames, show_existing_frame, no frame found). */
static int av1_parse(const mu8 *d, int n, Av1Seq *s, Av1Frame *f) {
    int pos = 0, have_seq = 0, have_hdr = 0;
    Av1Obu o;
    for (;;) {
        int r;
        if (pos >= n) break;
        if (!av1_next_obu(d, n, &pos, &o)) return 0;
        if (o.type == 1 && !have_seq) { if (!av1_seq(d + o.off, o.len, s)) return 0; have_seq = 1; }
        else if ((o.type == 3 || o.type == 6) && have_seq && !have_hdr) {
            Av1Br b; b.d = d + o.off; b.n = o.len; b.p = 0; b.err = 0;
            r = av1_frame_header(&b, s, o.tid, o.sid, f);
            if (r <= 0) return r;
            av1_align(&b);
            f->hdr_bytes = b.p >> 3;
            have_hdr = 1;
            if (o.type == 6 && !av1_tile_group(d, o.off + f->hdr_bytes, o.len - f->hdr_bytes, f, f)) return 0;
        }
        else if (o.type == 4 && have_hdr) { if (!av1_tile_group(d, o.off, o.len, f, f)) return 0; }
        if (have_hdr && f->ntiles == f->tile_cols * f->tile_rows && f->ntiles > 0) return 1;
    }
    return have_hdr ? 0 : -1;
}

#endif
