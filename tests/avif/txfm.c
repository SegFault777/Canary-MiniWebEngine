/* SPDX-License-Identifier: GPL-3.0-only */
/* The integer inverse transforms against their defining formulas in floating point, on random input. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MI_ALLOC(n) calloc(1, (n))
#define MI_FREE(p) free(p)
#include "../../src/mwe_img.h"
#include "../../src/mwe_av1txfm.h"

int main(void) {
    const double pi = 3.14159265358979323846; int it, n, kind, i, k, bad = 0; unsigned rnd = 5;
    for (kind = 0; kind < 3; kind++)
        for (n = 2; n <= (kind == 0 ? 6 : kind == 1 ? 4 : 5); n++) {
            int N = 1 << n; double worst = 0;
            for (it = 0; it < 2000; it++) {
                int in[64], T[64];
                for (i = 0; i < N; i++) { rnd = rnd * 1103515245u + 12345u; T[i] = in[i] = (int)((rnd >> 16) % 2001) - 1000; }
                if (kind == 0) av1_idct(T, n, 24); else if (kind == 1) av1_iadst(T, n, 24); else av1_iidentity(T, n);
                for (i = 0; i < N; i++) {
                    double x = 0;
                    if (kind == 0) for (k = 0; k < N; k++) x += in[k] * (k ? cos(pi * (2 * i + 1) * k / (2 * N)) : sqrt(0.5));
                    else if (kind == 1 && n == 2) for (k = 0; k < N; k++) x += in[k] * sin(pi * (i + 1) * (2 * k + 1) / 9) * 2 * sqrt(2.0) / 3;
                    else if (kind == 1) for (k = 0; k < N; k++) x += in[k] * sin(pi * (2 * i + 1) * (2 * k + 1) / (4 * N));
                    else x = in[i] * sqrt(N / 2.0);
                    if (fabs(x - T[i]) > worst) worst = fabs(x - T[i]);
                }
            }
            /* rounding adds up with the number of stages (about 10 at dct64 for inputs of +-1000); a wrong step is off by hundreds */
            if (worst > 16) { printf("%s%d: error %.1f\n", kind == 0 ? "dct" : kind == 1 ? "adst" : "identity", N, worst); bad = 1; }
            else printf("%s%d %.1f; ", kind == 0 ? "dct" : kind == 1 ? "adst" : "identity", N, worst);
        }
    /* the lossless Walsh-Hadamard transform: a DC input spreads evenly */
    { int T[4] = { 64, 0, 0, 0 }; av1_iwht4(T, 2); if (T[0] != 8 || T[1] != 8 || T[2] != 8 || T[3] != 8) { printf("wht: %d %d %d %d\n", T[0], T[1], T[2], T[3]); bad = 1; } }
    puts(bad ? "FAIL" : "ok"); return bad;
}
