/* SPDX-License-Identifier: GPL-3.0-only */
/* Prints the sequence and frame header values av1_parse() finds in a raw OBU file (or an AVIF file), one "name value" per line, using the
 * names of the AV1 specification (the names ffmpeg's trace_headers uses too). Used by tests/avif/run.sh and tests/avif/mkobu.py. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MI_ALLOC(n) calloc(1, (n))
#define MI_FREE(p) free(p)
#include "../../src/mwe_img.h"
static void P(const char *n, int v) { printf("%s %d\n", n, v); }
static void PI(const char *n, int i, int v) { printf("%s[%d] %d\n", n, i, v); }
int main(int argc, char **argv) {
    FILE *f; unsigned char *b; long n; Av1Seq s; Av1Frame *fr = (Av1Frame *)calloc(1, sizeof *fr); int r, i, off = 0, len;
    if (argc < 2 || !(f = fopen(argv[1], "rb"))) return 2;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    b = (unsigned char *)malloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) return 2;
    len = (int)n;
    { MAvif a; if (mav_parse(b, (int)n, &a) && a.plen > 0) { off = a.poff; len = a.plen; } }   /* an AVIF file: the primary item */
    r = av1_parse(b + off, len, &s, fr);
    P("result", r);
    if (r <= 0) return 1;
    P("seq_profile", s.profile); P("still_picture", s.still); P("reduced_still_picture_header", s.reduced);
    P("max_w", s.max_w); P("max_h", s.max_h); P("use_128x128_superblock", s.sb128); P("enable_superres", s.superres); P("enable_cdef", s.cdef);
    P("enable_restoration", s.restoration); P("bit_depth", s.depth); P("mono_chrome", s.mono); P("film_grain_params_present", s.film_grain);
    P("frame_type", fr->frame_type); P("show_frame", fr->show_frame); P("disable_cdf_update", fr->disable_cdf_update);
    P("allow_screen_content_tools", fr->allow_sct); P("allow_intrabc", fr->allow_intrabc);
    P("frame_width", fr->fw); P("frame_height", fr->fh); P("upscaled_width", fr->uw); P("render_width", fr->rw); P("render_height", fr->rh);
    P("use_superres", fr->use_superres); P("superres_denom", fr->superres_denom);
    P("tile_cols", fr->tile_cols); P("tile_rows", fr->tile_rows); P("tile_cols_log2", fr->tile_cols_log2); P("tile_rows_log2", fr->tile_rows_log2);
    P("context_update_tile_id", fr->ctx_update_tile_id); P("tile_size_bytes", fr->tile_size_bytes);
    for (i = 0; i <= fr->tile_cols; i++) PI("mi_col_start", i, fr->mi_col_starts[i]);
    for (i = 0; i <= fr->tile_rows; i++) PI("mi_row_start", i, fr->mi_row_starts[i]);
    P("base_q_idx", fr->base_q_idx); P("using_qmatrix", fr->using_qm);
    if (fr->using_qm) { P("qm_y", fr->qm_y); P("qm_u", fr->qm_u); P("qm_v", fr->qm_v); }
    P("segmentation_enabled", fr->seg_enabled); P("delta_q_present", fr->delta_q_present); P("delta_q_res", fr->delta_q_res);
    P("delta_lf_present", fr->delta_lf_present); P("delta_lf_res", fr->delta_lf_res); P("delta_lf_multi", fr->delta_lf_multi);
    P("coded_lossless", fr->coded_lossless); P("all_lossless", fr->all_lossless);
    for (i = 0; i < 4; i++) PI("loop_filter_level", i, fr->lf_level[i]);
    P("loop_filter_sharpness", fr->lf_sharp); P("loop_filter_delta_enabled", fr->lf_delta_enabled);
    P("cdef_damping_minus_3", fr->cdef_damping - 3); P("cdef_bits", fr->cdef_bits);
    for (i = 0; i < (1 << fr->cdef_bits); i++) { PI("cdef_y_pri_strength", i, fr->cdef_y_pri[i]); PI("cdef_y_sec_strength", i, fr->cdef_y_sec[i] == 4 ? 3 : fr->cdef_y_sec[i]);
        PI("cdef_uv_pri_strength", i, fr->cdef_uv_pri[i]); PI("cdef_uv_sec_strength", i, fr->cdef_uv_sec[i] == 4 ? 3 : fr->cdef_uv_sec[i]); }
    for (i = 0; i < 3; i++) PI("lr_type", i, fr->lr_type[i] == 0 ? 0 : fr->lr_type[i] == 3 ? 1 : fr->lr_type[i] == 1 ? 2 : 3);   /* the raw 2-bit code */
    P("uses_lr", fr->uses_lr); if (fr->uses_lr) { P("lr_size_y", fr->lr_size[0]); P("lr_size_uv", fr->lr_size[1]); }
    P("tx_mode", fr->tx_mode); P("reduced_tx_set", fr->reduced_tx_set);
    P("apply_grain", fr->grain.apply);
    if (fr->grain.apply) { P("grain_seed", fr->grain.seed); P("num_y_points", fr->grain.ny); P("num_cb_points", fr->grain.ncb); P("num_cr_points", fr->grain.ncr); P("ar_coeff_lag", fr->grain.lag); P("overlap_flag", fr->grain.overlap); }
    P("header_bytes", fr->hdr_bytes); P("ntiles", fr->ntiles);
    for (i = 0; i < fr->ntiles; i++) printf("tile %d row %d col %d bytes %d\n", i, fr->tiles[i].row, fr->tiles[i].col, fr->tiles[i].len);
    return 0;
}
