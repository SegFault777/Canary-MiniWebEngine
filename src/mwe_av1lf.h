/* SPDX-License-Identifier: GPL-3.0-only */
/* AV1 deblocking filter (7.14) for intra frames: every transform edge is filtered. Include after mwe_av1.h. */
#ifndef MWE_AV1LF_H
#define MWE_AV1LF_H

typedef struct {
    int mi_rows, mi_cols, fw, fh, sx, sy, planes, depth, sharp, delta_multi, delta_enabled, intra_delta;
    int level[4];
    const unsigned char *tx[3];                 /* per plane: transform size at [ row >> sy ][ col >> sx ] */
    const signed char *delta_lf;                /* 4 values per 4 x 4 block */
} Av1Lf;

static int av1_lf_level(const Av1Lf *f, int row, int col, int plane, int pass) {
    int i = plane ? plane + 1 : pass;
    int lvl = f->level[i] + f->delta_lf[((size_t)row * f->mi_cols + col) * 4 + (f->delta_multi ? i : 0)];
    lvl = lvl < 0 ? 0 : lvl > 63 ? 63 : lvl;
    if (f->delta_enabled) { lvl += f->intra_delta * (1 << (lvl >> 5)); lvl = lvl < 0 ? 0 : lvl > 63 ? 63 : lvl; }
    return lvl;
}

static int av1_lf_abs(int v) { return v < 0 ? -v : v; }

/* One line of samples across an edge: q[0] is the first sample after it, `step` the distance to the next one. */
static void av1_lf_line(unsigned short *q, int step, int plane, int size, int lvl, int limit, int blimit, int depth) {
    int shift = depth - 8, len = size == 4 ? 4 : plane ? 6 : size == 8 ? 8 : 16, reach = len / 2, i, j;
    int p0 = q[-step], p1 = q[-2 * step], q0 = q[0], q1 = q[step], one = 1 << shift, flat, flat2, hev, thresh = (lvl >> 4) << shift;
    if (len == 16) reach = 4;                                   /* the masks look at 4 samples; only flatMask2 looks further */
    limit <<= shift; blimit <<= shift;
    if (av1_lf_abs(p0 - q0) * 2 + av1_lf_abs(p1 - q1) / 2 > blimit) return;
    for (i = 1; i < reach; i++)
        if (av1_lf_abs(q[-(i + 1) * step] - q[-i * step]) > limit || av1_lf_abs(q[i * step] - q[(i - 1) * step]) > limit) return;
    flat = size >= 8;
    for (i = 1; flat && i < reach; i++)
        if (av1_lf_abs(q[-(i + 1) * step] - p0) > one || av1_lf_abs(q[i * step] - q0) > one) flat = 0;
    if (flat) {
        int log2 = 3, n, n2, f[16], lo, hi;
        flat2 = size >= 16;
        for (i = 4; flat2 && i < 7; i++)
            if (av1_lf_abs(q[-(i + 1) * step] - p0) > one || av1_lf_abs(q[i * step] - q0) > one) flat2 = 0;
        if (flat2) log2 = 4;
        n = log2 == 4 ? 6 : plane ? 2 : 3;
        n2 = log2 == 3 && !plane ? 0 : 1;
        lo = -(n + 1); hi = n;
        for (i = -n; i < n; i++) {
            int t = 0;
            for (j = -n; j <= n; j++) {
                int k = i + j; k = k < lo ? lo : k > hi ? hi : k;
                t += q[k * step] * (j >= -n2 && j <= n2 ? 2 : 1);
            }
            f[i + n] = (t + (1 << (log2 - 1))) >> log2;
        }
        for (i = -n; i < n; i++) q[i * step] = (unsigned short)f[i + n];
        return;
    }
    {                                                           /* narrow filter */
        int mid = 0x80 << shift, ps1 = p1 - mid, ps0 = p0 - mid, qs0 = q0 - mid, qs1 = q1 - mid, v, f1, f2, lim = 1 << (depth - 1);
#define AV1_C4(x) ((x) < -lim ? -lim : (x) > lim - 1 ? lim - 1 : (x))
        hev = av1_lf_abs(p1 - p0) > thresh || av1_lf_abs(q1 - q0) > thresh;
        v = hev ? AV1_C4(ps1 - qs1) : 0;
        v = v + 3 * (qs0 - ps0); v = AV1_C4(v);
        f1 = v + 4; f1 = AV1_C4(f1) >> 3;
        f2 = v + 3; f2 = AV1_C4(f2) >> 3;
        v = qs0 - f1; q[0] = (unsigned short)(AV1_C4(v) + mid);
        v = ps0 + f2; q[-step] = (unsigned short)(AV1_C4(v) + mid);
        if (!hev) {
            f1 = (f1 + 1) >> 1;
            v = qs1 - f1; q[step] = (unsigned short)(AV1_C4(v) + mid);
            v = ps1 + f1; q[-2 * step] = (unsigned short)(AV1_C4(v) + mid);
        }
#undef AV1_C4
    }
}

static void av1_deblock(const Av1Lf *f, unsigned short *const *planes, const int *strides) {
    int plane, pass, row, col, i, shift = f->sharp > 4 ? 2 : f->sharp > 0 ? 1 : 0;
    for (plane = 0; plane < f->planes; plane++) {
        int sx = plane ? f->sx : 0, sy = plane ? f->sy : 0, stride = strides[plane];
        if (plane && !f->level[1 + plane]) continue;
        for (pass = 0; pass < 2; pass++)
            for (row = 0; row < f->mi_rows; row += 1 << sy)
                for (col = 0; col < f->mi_cols; col += 1 << sx) {
                    int x = col * 4, y = row * 4, r = row | sy, c = col | sx, xp = x >> sx, yp = y >> sy, tx, ptx, size, a, b, lvl, limit;
                    size_t at, prev;
                    if (x >= f->fw || y >= f->fh || (!pass && !x) || (pass && !y)) continue;
                    at = (size_t)(r >> sy) * f->mi_cols + (c >> sx);
                    tx = f->tx[plane][at];
                    if ((pass ? yp % av1_Tx_Height[tx] : xp % av1_Tx_Width[tx]) != 0) continue;
                    prev = pass ? (size_t)((r - (1 << sy)) >> sy) * f->mi_cols + (c >> sx) : (size_t)(r >> sy) * f->mi_cols + ((c - (1 << sx)) >> sx);
                    ptx = f->tx[plane][prev];
                    a = pass ? av1_Tx_Height[tx] : av1_Tx_Width[tx]; b = pass ? av1_Tx_Height[ptx] : av1_Tx_Width[ptx];
                    size = a < b ? a : b;
                    if (size > (plane ? 8 : 16)) size = plane ? 8 : 16;
                    lvl = av1_lf_level(f, r, c, plane, pass);
                    if (!lvl) lvl = av1_lf_level(f, pass ? r - (1 << sy) : r, pass ? c : c - (1 << sx), plane, pass);
                    if (!lvl) continue;
                    limit = lvl >> shift;
                    if (f->sharp > 0 && limit > 9 - f->sharp) limit = 9 - f->sharp;
                    if (limit < 1) limit = 1;
                    for (i = 0; i < 4; i++) {
                        unsigned short *q = planes[plane] + (size_t)(yp + (pass ? 0 : i)) * stride + xp + (pass ? i : 0);
                        av1_lf_line(q, pass ? stride : 1, plane, size, lvl, limit, 2 * (lvl + 2) + limit, f->depth);
                    }
                }
    }
}
#endif
