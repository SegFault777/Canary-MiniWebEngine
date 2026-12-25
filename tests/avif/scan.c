/* SPDX-License-Identifier: GPL-3.0-only */
/* Every (transform size, transform type) pair must select a scan that visits each coded coefficient exactly once. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MI_ALLOC(n) calloc(1, (n))
#define MI_FREE(p) free(p)
#include "../../src/mwe_img.h"
#include "../../src/mwe_av1blk.h"
int main(void) {
    int tx, type, i, bad = 0;
    for (tx = 0; tx < 19; tx++) for (type = 0; type < 16; type++) {
        const unsigned short *s = av1_get_scan(tx, type); char seen[1024]; int n = av1_scan_len(tx);
        memset(seen, 0, sizeof seen);
        for (i = 0; i < n; i++) { if (s[i] >= n || seen[s[i]]) { printf("tx %d type %d: bad entry %d\n", tx, type, i); bad = 1; break; } seen[s[i]] = 1; }
    }
    /* direction: in a 4x4 block the row scan goes right first, the column scan goes down first */
    if (av1_get_scan(0, 10)[1] != 1 || av1_get_scan(0, 11)[1] != 4) { puts("row / column scans swapped"); bad = 1; }
    puts(bad ? "FAIL" : "ok"); return bad;
}
