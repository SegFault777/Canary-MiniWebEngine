/* SPDX-License-Identifier: GPL-3.0-only */
/* Random input: CDEF indices, quantizer / loop-filter deltas and transform sizes must stay in their legal ranges. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MI_ALLOC(n) calloc(1, (n))
#define MI_FREE(p) free(p)
#include "../../src/mwe_img.h"
#include "../../src/mwe_av1blk.h"
#define CHECK(x) do { if (!(x)) { printf("case %d: %s\n", it, #x); return 1; } } while (0)

int main(void) {
    static Av1Cdf cdf; unsigned char data[256]; int it, i; unsigned rnd = 11; int split = 0, moved = 0;
    for (it = 0; it < 40000; it++) {
        Av1Sym sym; int size = it % 22, q, lf[4] = { 0, 0, 0, 0 }, tx, max; signed char cd[4] = { -1, -1, -1, -1 };
        for (i = 0; i < (int)sizeof data; i++) { rnd = rnd * 1103515245u + 12345u; data[i] = (unsigned char)(rnd >> 16); }
        av1_cdf_init(&cdf, it % 4); av1_sym_init(&sym, data, sizeof data, 0);
        av1_read_cdef(&sym, cd, 0, 0, size, it % 4);
        CHECK(cd[0] >= 0 && cd[0] < 1 << (it % 4));
        CHECK(cd[1] == (av1_Num_4x4_Blocks_Wide[size] > 16 ? cd[0] : -1));
        CHECK(cd[2] == (av1_Num_4x4_Blocks_High[size] > 16 ? cd[0] : -1));
        q = av1_read_delta_q(&sym, &cdf, 1 + it % 255, it % 4); CHECK(q >= 1 && q <= 255); moved += q != 1 + it % 255;
        av1_read_delta_lf(&sym, &cdf, lf, it & 1, it & 2 ? 3 : 1, it % 4);
        for (i = 0; i < 4; i++) CHECK(lf[i] >= -63 && lf[i] <= 63);
        CHECK(it & 1 || (!lf[1] && !lf[2] && !lf[3]));
        max = av1_Max_Tx_Size_Rect[size];
        tx = av1_read_tx_size(&sym, &cdf, size, 0, 2, it % 3 * 32, it % 5 * 16);
        CHECK(tx >= 0 && tx < 19 && av1_Tx_Width[tx] <= av1_Tx_Width[max] && av1_Tx_Height[tx] <= av1_Tx_Height[max]);
        CHECK(av1_read_tx_size(&sym, &cdf, size, 1, 2, 0, 0) == 0);
        CHECK(av1_read_tx_size(&sym, &cdf, size, 0, 1, 0, 0) == max);
        split += tx != max;
    }
    if (!split || !moved) { puts("a branch was never reached"); return 1; }
    puts("ok"); return 0;
}
