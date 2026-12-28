/* SPDX-License-Identifier: GPL-3.0-only */
/* The 2D inverse transform for every size and type against floating point, plus dequantization and residual adding. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MI_ALLOC(n) calloc(1, (n))
#define MI_FREE(p) free(p)
#include "../../src/mwe_img.h"
#include "../../src/mwe_av1txfm.h"

static const double pi = 3.14159265358979323846;
/* names in TX type order: column transform first, row transform second (D dct, A adst or flipadst, I identity) */
static const char *col = "DADAADAAAIDIAIAI", *row = "DDAADAAAAIIDIAIA";
static void flt(const double *in, double *out, int N, char kind) {
    int i, k;
    for (i = 0; i < N; i++) {
        double x = 0;
        if (kind == 'D') for (k = 0; k < N; k++) x += in[k] * (k ? cos(pi * (2 * i + 1) * k / (2 * N)) : sqrt(0.5));
        else if (kind == 'A' && N == 4) for (k = 0; k < N; k++) x += in[k] * sin(pi * (i + 1) * (2 * k + 1) / 9) * 2 * sqrt(2.0) / 3;
        else if (kind == 'A') for (k = 0; k < N; k++) x += in[k] * sin(pi * (2 * i + 1) * (2 * k + 1) / (4 * N));
        else x = in[i] * sqrt(N / 2.0);
        out[i] = x;
    }
}

int main(void) {
    static int dq[1024], res[4096]; static double mid[4096]; int tx, type, i, j, it, bad = 0, done = 0; unsigned rnd = 9; double worst = 0;
    for (tx = 0; tx < 19; tx++) for (type = 0; type < 16; type++) {
        int w = av1_Tx_Width[tx], h = av1_Tx_Height[tx], tw = w < 32 ? w : 32, th = h < 32 ? h : 32;
        /* ADST stops at 16 and identity at 32 */
        if ((row[type] == 'A' && w > 16) || (col[type] == 'A' && h > 16) || (row[type] == 'I' && w > 32) || (col[type] == 'I' && h > 32)) continue;
        for (it = 0; it < 20; it++) {
            double e = 0;
            for (i = 0; i < tw * th; i++) { rnd = rnd * 1103515245u + 12345u; dq[i] = (int)((rnd >> 16) % 401) - 200; }
            av1_inverse_2d(dq, res, tx, type, 0, 8);
            for (i = 0; i < h; i++) {
                double a[64], b[64], k = (w == 2 * h || h == 2 * w) ? sqrt(0.5) : 1;
                for (j = 0; j < w; j++) a[j] = i < th && j < tw ? dq[i * tw + j] * k : 0;
                flt(a, b, w, row[type]);
                for (j = 0; j < w; j++) mid[i * w + j] = b[j] / (1 << av1_Transform_Row_Shift[tx]);
            }
            for (j = 0; j < w; j++) {
                double a[64], b[64];
                for (i = 0; i < h; i++) a[i] = mid[i * w + j];
                flt(a, b, h, col[type]);
                for (i = 0; i < h; i++) { double d = fabs(b[i] / 16 - res[i * w + j]); if (d > e) e = d; }
            }
            if (e > worst) worst = e;
            if (e > 4) { printf("tx %d type %d: error %.1f\n", tx, type, e); bad = 1; break; }
        }
        done++;
    }
    /* dequantization: DC and AC quantizers, the divisor of large transforms, the sign */
    { static int q[1024], out[1024]; q[0] = 3; q[1] = -5;
      av1_dequantize(q, out, 0, 0, 10, 20, 15, 0, 8); if (out[0] != 30 || out[1] != -100) { puts("dequant 4x4"); bad = 1; }
      av1_dequantize(q, out, 3, 0, 10, 20, 15, 0, 8); if (out[0] != 15 || out[1] != -50) { puts("dequant 32x32"); bad = 1; }
      av1_dequantize(q, out, 4, 0, 10, 20, 15, 0, 8); if (out[0] != 7 || out[1] != -25) { puts("dequant 64x64"); bad = 1; } }
    /* the divisor of every transform size, as listed in 7.12.3 (TX_* order) */
    { static const int den[19] = { 1, 1, 1, 2, 4, 1, 1, 1, 1, 2, 2, 4, 4, 1, 1, 1, 1, 2, 2 }; static int q[1024], out[1024]; q[0] = 8;
      for (tx = 0; tx < 19; tx++) { av1_dequantize(q, out, tx, 0, 10, 10, 15, 0, 8); if (out[0] != 80 / den[tx]) { printf("divisor of tx %d\n", tx); bad = 1; } } }
    /* adding: FLIPADST types mirror, and samples are clipped */
    { unsigned short p[16]; int r[16] = { 300, -300 };
      for (i = 0; i < 16; i++) p[i] = 100;
      av1_add_residual(p, 4, r, 0, 6, 8); if (p[15] != 255 || p[14] != 0 || p[0] != 100) { puts("flip / clip"); bad = 1; } }
    printf("%d size/type pairs, worst %.1f: ", done, worst);
    puts(bad ? "FAIL" : "ok"); return bad;
}
