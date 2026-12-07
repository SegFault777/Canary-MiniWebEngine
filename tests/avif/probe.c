/* SPDX-License-Identifier: GPL-3.0-only */
/* Prints what mav_parse() finds in an AVIF file: w h dw dh depth mono sx sy still rot mirror alpha grid. Used by tests/avif/run.sh. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MI_ALLOC(n) malloc((size_t)(n))
#define MI_FREE(p) free(p)
#include "../../src/mwe_img.h"
int main(int argc, char **argv) {
    FILE *f; unsigned char *b; long n; MAvif a; int w = 0, h = 0, fm;
    if (argc < 2 || !(f = fopen(argv[1], "rb"))) return 2;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    b = (unsigned char *)malloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) return 2;
    fm = mi_probe(b, (int)n, &w, &h);
    if (!mav_parse(b, (int)n, &a)) { printf("avif: not parsed (probe=%d)\n", fm); return 1; }
    printf("probe=%d w=%d h=%d dw=%d dh=%d depth=%d mono=%d sx=%d sy=%d still=%d reduced=%d rot=%d mirror=%d alpha=%d grid=%d seqw=%d seqh=%d\n",
           fm, a.w, a.h, a.dw, a.dh, a.depth, a.mono, a.sx, a.sy, a.still, a.reduced, a.rot, a.mirror, a.alpha, a.grid, a.max_w, a.max_h);
    return 0;
}
