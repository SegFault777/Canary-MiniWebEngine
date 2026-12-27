/* SPDX-License-Identifier: GPL-3.0-only */
/* Reads coefficient blocks from random bytes for every transform size: coefficients may only appear at the first `eob` scan
 * positions, the last of those is nonzero, and the transform type belongs to its set. Not a reference-decoder comparison. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MI_ALLOC(n) calloc(1, (n))
#define MI_FREE(p) free(p)
#include "../../src/mwe_img.h"
#include "../../src/mwe_av1blk.h"
#define CHECK(x) do { if (!(x)) { printf("case %d: %s\n", it, #x); return 1; } } while (0)

int main(void) {
    static Av1Cdf cdf; static Av1Coeffs k; unsigned char data[8192]; int it, i; unsigned rnd = 3; int zero = 0, big = 0, types = 0;
    for (it = 0; it < 20000; it++) {
        Av1Sym sym; static char inscan[1024]; const unsigned short *scan; int set;
        for (i = 0; i < (int)sizeof data; i++) { rnd = rnd * 1103515245u + 12345u; data[i] = (unsigned char)(rnd >> 16); }
        av1_cdf_init(&cdf, it % 4); av1_sym_init(&sym, data, sizeof data, 0);
        memset(&k, 0, sizeof k);
        k.tx = it % 19; k.plane = it / 19 % 3; k.skip_ctx = it % 13; k.dc_ctx = it % 3; k.qindex = 100;
        k.reduced_tx_set = it / 57 & 1; k.lossless = k.tx == 0 && it / 114 % 4 == 0; k.intra_dir = it % 13; k.uv_mode = it % 14;
        av1_read_coeffs(&sym, &cdf, &k);
        if (!k.eob) { zero++; continue; }
        set = av1_tx_set_intra(k.tx, k.reduced_tx_set);
        CHECK(k.tx_type < 16 && av1_Tx_Type_In_Set_Intra[set][k.tx_type]);
        CHECK(k.eob <= av1_scan_len(k.tx));
        scan = av1_get_scan(k.tx, k.tx_type); memset(inscan, 0, sizeof inscan);
        for (i = 0; i < k.eob; i++) inscan[scan[i]] = 1;
        for (i = 0; i < 1024; i++) CHECK(inscan[i] || !k.quant[i]);
        CHECK(k.quant[scan[k.eob - 1]] != 0);
        CHECK(k.cul_level >= 1 && k.cul_level <= 63 && k.dc_category <= 2);
        for (i = 0; i < 1024; i++) big += abs(k.quant[i]) > 14;
        types |= 1 << k.tx_type;
    }
    if (!zero || !big || types != (1 | 2 | 4 | 8 | 1 << 9 | 1 << 10 | 1 << 11)) { printf("coverage: zero %d big %d types %x\n", zero, big, types); return 1; }
    puts("ok"); return 0;
}
