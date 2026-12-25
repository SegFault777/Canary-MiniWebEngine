/* SPDX-License-Identifier: GPL-3.0-only */
/* Drives the partition tree with random bytes: whatever the symbols are, the blocks must cover every 4x4 position of the
 * frame exactly once. This checks structure and memory safety, not agreement with another decoder. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MI_ALLOC(n) calloc(1, (n))
#define MI_FREE(p) free(p)
#include "../../src/mwe_img.h"
#include "../../src/mwe_av1blk.h"

static unsigned char *hits; static int seen_size[22];
static void block(Av1Part *p, int r, int c, int size) {
    int x, y;
    seen_size[size] = 1;
    for (y = r; y < r + av1_Num_4x4_Blocks_High[size] && y < p->mi_rows; y++)
        for (x = c; x < c + av1_Num_4x4_Blocks_Wide[size] && x < p->mi_cols; x++) hits[y * p->mi_cols + x]++;
}

int main(void) {
    static Av1Cdf cdf; unsigned char data[4096]; int it, i, r, c, kinds = 0; unsigned rnd = 1;
    for (it = 0; it < 4000; it++) {
        Av1Sym sym; Av1Part p; int sb = it & 1 ? AV1_B128 : 12, step = it & 1 ? 32 : 16;
        for (i = 0; i < (int)sizeof data; i++) { rnd = rnd * 1103515245u + 12345u; data[i] = (unsigned char)(rnd >> 16); }
        av1_cdf_init(&cdf, 0); av1_sym_init(&sym, data, sizeof data, it & 2);
        memset(&p, 0, sizeof p); p.sym = &sym; p.cdf = &cdf; p.block = block;
        p.mi_rows = 2 + 2 * (it % 37); p.mi_cols = 2 + 2 * (it / 37 % 41);
        p.row1 = p.mi_rows; p.col1 = p.mi_cols;
        p.mi_sizes = calloc(p.mi_rows, p.mi_cols); hits = calloc(p.mi_rows, p.mi_cols);
        for (r = 0; r < p.mi_rows; r += step) for (c = 0; c < p.mi_cols; c += step) av1_decode_partition(&p, r, c, sb);
        for (i = 0; i < p.mi_rows * p.mi_cols; i++)
            if (hits[i] != 1) { printf("case %d: position %d covered %d times\n", it, i, hits[i]); return 1; }
        free(p.mi_sizes); free(hits);
    }
    for (i = 0; i < 22; i++) kinds += seen_size[i];
    if (kinds < 22) { printf("only %d of 22 block sizes reached\n", kinds); return 1; }
    puts("ok"); return 0;
}
