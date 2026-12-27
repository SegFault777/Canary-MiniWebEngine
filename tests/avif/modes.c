/* SPDX-License-Identifier: GPL-3.0-only */
/* Reads intra mode symbols from random bytes for every block size: values stay in range, conditional symbols appear only when
 * allowed, and every branch is reached. Checks ranges and memory safety, not agreement with another decoder. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MI_ALLOC(n) calloc(1, (n))
#define MI_FREE(p) free(p)
#include "../../src/mwe_img.h"
#include "../../src/mwe_av1blk.h"
#define CHECK(x) do { if (!(x)) { printf("case %d: %s\n", it, #x); return 1; } } while (0)

int main(void) {
    static Av1Cdf cdf; unsigned char data[256]; int it, i; unsigned rnd = 7; int cfl = 0, fi = 0, ang = 0, skips = 0;
    for (it = 0; it < 40000; it++) {
        Av1Sym sym; Av1Modes m; int size = it % 22, chroma = it / 22 & 1, lossless = it / 44 & 1, filt = it / 88 & 1, ok;
        for (i = 0; i < (int)sizeof data; i++) { rnd = rnd * 1103515245u + 12345u; data[i] = (unsigned char)(rnd >> 16); }
        av1_cdf_init(&cdf, it % 4); av1_sym_init(&sym, data, sizeof data, 0);
        ok = av1_cfl_allowed(size, lossless, 1, 1);
        skips += av1_read_skip(&sym, &cdf, it & 1, it >> 1 & 1);
        av1_read_intra_modes(&sym, &cdf, &m, size, it % 13, it / 13 % 13, chroma, ok, filt, 0);
        CHECK(m.y_mode < 13 && m.uv_mode < (ok ? 14 : 13));
        CHECK(m.angle_y >= -3 && m.angle_y <= 3 && m.angle_uv >= -3 && m.angle_uv <= 3);
        CHECK(size >= AV1_B8X8 || (!m.angle_y && !m.angle_uv));
        CHECK(chroma || (!m.uv_mode && !m.cfl_u && !m.cfl_v));
        CHECK(m.cfl_u >= -16 && m.cfl_u <= 16 && m.cfl_v >= -16 && m.cfl_v <= 16);
        CHECK(m.uv_mode == AV1_UV_CFL_PRED ? (m.cfl_u || m.cfl_v) : (!m.cfl_u && !m.cfl_v));
        CHECK(!m.use_filter_intra || (filt && !m.y_mode && 4 * av1_Num_4x4_Blocks_Wide[size] <= 32 && 4 * av1_Num_4x4_Blocks_High[size] <= 32));
        CHECK(m.filter_intra_mode < 5);
        cfl += m.uv_mode == AV1_UV_CFL_PRED; fi += m.use_filter_intra; ang += m.angle_y != 0;
    }
    if (!cfl || !fi || !ang || !skips) { puts("a branch was never reached"); return 1; }
    puts("ok"); return 0;
}
