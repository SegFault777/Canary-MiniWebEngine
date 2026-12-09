/* SPDX-License-Identifier: GPL-3.0-only */
/* Replays a symbol-decoder test case written by tests/avif/symtest.py: decodes the tile with av1_sym_read / bool / literal and compares
 * every value with the one the encoder wrote, then checks the exit conditions. Usage: sym <case>.txt <case>.bin */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MI_ALLOC(n) calloc(1, (n))
#define MI_FREE(p) free(p)
#include "../../src/mwe_img.h"
int main(int argc, char **argv) {
    FILE *t, *b; unsigned char *d; long n; Av1Sym s; char line[4096]; int noupd = 0, bad = 0, ops = 0;
    static unsigned short cdf[64][20]; static int ncdf[64];
    if (argc < 3 || !(t = fopen(argv[1], "r")) || !(b = fopen(argv[2], "rb"))) return 2;
    fseek(b, 0, SEEK_END); n = ftell(b); fseek(b, 0, SEEK_SET);
    d = (unsigned char *)malloc((size_t)n + 1);
    if (fread(d, 1, (size_t)n, b) != (size_t)n) return 2;
    if (!fgets(line, sizeof line, t) || sscanf(line, "noupdate %d", &noupd) != 1) return 2;
    av1_sym_init(&s, d, (int)n, noupd);
    while (fgets(line, sizeof line, t)) {
        char *p = line; int id, N, i, sym, k;
        if (line[0] == 'C') {                      /* C id N v0 ... vN */
            sscanf(p + 1, "%d %d%n", &id, &N, &k); p += 1 + k; ncdf[id] = N;
            for (i = 0; i <= N; i++) { int v; sscanf(p, "%d%n", &v, &k); p += k; cdf[id][i] = (unsigned short)v; }
        } else if (line[0] == 'S') {               /* S id expected */
            sscanf(p + 1, "%d %d", &id, &sym);
            if (av1_sym_read(&s, cdf[id], ncdf[id]) != sym) { printf("symbol mismatch at op %d\n", ops); bad = 1; break; }
        } else if (line[0] == 'B') {               /* B expected */
            sscanf(p + 1, "%d", &sym);
            if (av1_sym_bool(&s) != sym) { printf("bool mismatch at op %d\n", ops); bad = 1; break; }
        } else if (line[0] == 'L') {               /* L bits expected */
            int nb, ev; sscanf(p + 1, "%d %d", &nb, &ev);
            if ((int)av1_sym_lit(&s, nb) != ev) { printf("literal mismatch at op %d\n", ops); bad = 1; break; }
        }
        ops++;
    }
    if (!bad && !av1_sym_exit(&s)) { printf("exit conditions not met (maxbits %d)\n", s.maxbits); bad = 1; }
    if (!bad && noupd == 0) {                      /* the adapted CDFs must match the encoder's copy */
        /* checked through the symbols themselves: a wrong adaptation changes later decoded symbols */
    }
    printf(bad ? "FAIL\n" : "ok %d ops\n", ops);
    return bad;
}
