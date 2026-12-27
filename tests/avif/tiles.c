/* SPDX-License-Identifier: GPL-3.0-only */
/* Parses all tiles of an AVIF file's primary image and checks that each tile ends exactly where its padding says. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MI_ALLOC(n) malloc((size_t)(n))
#define MI_FREE(p) free(p)
#include "../../src/mwe_img.h"
#include "../../src/mwe_av1blk.h"
int main(int argc, char **argv) {
    FILE *fp; unsigned char *b; long n; MAvif a; static Av1Seq q; static Av1Frame f; static Av1Tiles t; int r;
    if (argc < 2 || !(fp = fopen(argv[1], "rb"))) return 2;
    fseek(fp, 0, SEEK_END); n = ftell(fp); fseek(fp, 0, SEEK_SET);
    b = (unsigned char *)malloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, fp) != (size_t)n) return 2;
    if (!mav_parse(b, (int)n, &a) || !a.plen || av1_parse(b + a.poff, a.plen, &q, &f) != 1) { puts("headers not parsed"); return 2; }
    r = av1_decode_tiles(b + a.poff, &q, &f, &t);
    printf("result=%d %dx%d q=%d tiles=%d blocks=%ld coded_tx=%ld sb128=%d lr=%d sct=%d\n",
           r, f.fw, f.fh, f.base_q_idx, f.ntiles, t.blocks, t.coded_tx, q.sb128, f.uses_lr, f.allow_sct);
    free(b);
    return r == 1 ? 0 : 1;
}
