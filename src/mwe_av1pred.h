/* SPDX-License-Identifier: GPL-3.0-only */
/* AV1 intra prediction (7.11.2) and chroma-from-luma (7.11.5). Include after mwe_av1.h.
 * Modes: 0 DC, 1..8 directional, 9 SMOOTH, 10 SMOOTH_V, 11 SMOOTH_H, 12 PAETH. */
#ifndef MWE_AV1PRED_H
#define MWE_AV1PRED_H

typedef struct {
    int w, h, lw, lh;                           /* the transform block being predicted and its log2 sizes */
    int have_left, have_above, have_above_right, have_below_left;
    int mode, angle_delta, filter_mode;         /* filter_mode: -1 = not a filter-intra block */
    int edge_filter, smooth_neighbour;          /* sequence flag; a neighbouring block uses a smooth mode */
    int max_x, max_y, depth;                    /* last valid sample position of the plane */
} Av1Pred;

static int av1_clip_px(int v, int depth) { int m = (1 << depth) - 1; return v < 0 ? 0 : v > m ? m : v; }

static const unsigned char *av1_sm_weights(int log2) {
    return log2 == 2 ? av1_Sm_Weights_Tx_4x4 : log2 == 3 ? av1_Sm_Weights_Tx_8x8 : log2 == 4 ? av1_Sm_Weights_Tx_16x16
         : log2 == 5 ? av1_Sm_Weights_Tx_32x32 : av1_Sm_Weights_Tx_64x64;
}

static int av1_edge_strength(int wh, int smooth, int delta) {
    int d = delta < 0 ? -delta : delta;
    if (!smooth) {
        if (wh <= 8) return d >= 56;
        if (wh <= 16) return d >= 40;
        if (wh <= 24) return d >= 32 ? 3 : d >= 16 ? 2 : d >= 8;
        if (wh <= 32) return d >= 32 ? 3 : d >= 4 ? 2 : 1;
        return 3;
    }
    if (wh <= 8) return d >= 64 ? 2 : d >= 40;
    if (wh <= 16) return d >= 48 ? 2 : d >= 20;
    if (wh <= 24) return d >= 4 ? 3 : 0;
    return 3;
}

static void av1_edge_filter(int *buf, int sz, int strength) {           /* buf[-1 .. sz-2] */
    static const unsigned char kernel[3][5] = { { 0, 4, 8, 4, 0 }, { 0, 5, 6, 5, 0 }, { 2, 4, 4, 4, 2 } };
    int edge[132], i, j;
    if (!strength) return;
    for (i = 0; i < sz; i++) edge[i] = buf[i - 1];
    for (i = 1; i < sz; i++) {
        int s = 0;
        for (j = 0; j < 5; j++) { int k = i - 2 + j; s += kernel[strength - 1][j] * edge[k < 0 ? 0 : k > sz - 1 ? sz - 1 : k]; }
        buf[i - 1] = (s + 8) >> 4;
    }
}

static void av1_edge_upsample(int *buf, int n, int depth) {             /* buf[-1 .. n-1] in, buf[-2 .. 2n-2] out */
    int dup[140], i;
    dup[0] = buf[-1];
    for (i = -1; i < n; i++) dup[i + 2] = buf[i];
    dup[n + 2] = buf[n - 1];
    buf[-2] = dup[0];
    for (i = 0; i < n; i++) {
        int s = -dup[i] + 9 * dup[i + 1] + 9 * dup[i + 2] - dup[i + 3];
        buf[2 * i - 1] = av1_clip_px((s + 8) >> 4, depth);
        buf[2 * i] = dup[i + 2];
    }
}

static void av1_pred_directional(const Av1Pred *p, int *above, int *left, unsigned short *dst, int stride, int x, int y) {
    int w = p->w, h = p->h, i, j, angle = av1_Mode_To_Angle[p->mode] + p->angle_delta * 3, up_a = 0, up_l = 0, dx = 0, dy = 0;
    if (p->edge_filter) {
        int smooth = p->smooth_neighbour, n;
        if (angle != 90 && angle != 180) {
            if (angle > 90 && angle < 180 && w + h >= 24) above[-1] = left[-1] = (left[0] * 5 + above[-1] * 6 + above[0] * 5 + 8) >> 4;
            if (p->have_above) {
                n = (w < p->max_x - x + 1 ? w : p->max_x - x + 1) + (angle < 90 ? h : 0) + 1;
                av1_edge_filter(above, n, av1_edge_strength(w + h, smooth, angle - 90));
            }
            if (p->have_left) {
                n = (h < p->max_y - y + 1 ? h : p->max_y - y + 1) + (angle > 180 ? w : 0) + 1;
                av1_edge_filter(left, n, av1_edge_strength(w + h, smooth, angle - 180));
            }
        }
        {
            int da = angle - 90 < 0 ? 90 - angle : angle - 90, dl = angle - 180 < 0 ? 180 - angle : angle - 180;
            int small = w + h <= (smooth ? 8 : 16);
            up_a = da > 0 && da < 40 && small; up_l = dl > 0 && dl < 40 && small;
        }
        if (up_a) av1_edge_upsample(above, w + (angle < 90 ? h : 0), p->depth);
        if (up_l) av1_edge_upsample(left, h + (angle > 180 ? w : 0), p->depth);
    }
    if (angle < 90) dx = av1_Dr_Intra_Derivative[angle];
    else if (angle > 90 && angle < 180) { dx = av1_Dr_Intra_Derivative[180 - angle]; dy = av1_Dr_Intra_Derivative[angle - 90]; }
    else if (angle > 180) dy = av1_Dr_Intra_Derivative[270 - angle];
    for (i = 0; i < h; i++) for (j = 0; j < w; j++) {
        int v;
        if (angle < 90) {
            int idx = (i + 1) * dx, base = (idx >> (6 - up_a)) + (j << up_a), sh = ((idx << up_a) >> 1) & 31, maxb = (w + h - 1) << up_a;
            v = base < maxb ? (above[base] * (32 - sh) + above[base + 1] * sh + 16) >> 5 : above[maxb];
        } else if (angle > 90 && angle < 180) {
            int idx = (j << 6) - (i + 1) * dx, base = idx >> (6 - up_a);
            if (base >= -(1 << up_a)) {
                int sh = ((idx * (1 << up_a)) >> 1) & 31;
                v = (above[base] * (32 - sh) + above[base + 1] * sh + 16) >> 5;
            } else {
                int idy = (i << 6) - (j + 1) * dy, b = idy >> (6 - up_l), sh = ((idy * (1 << up_l)) >> 1) & 31;
                v = (left[b] * (32 - sh) + left[b + 1] * sh + 16) >> 5;
            }
        } else if (angle > 180) {
            int idx = (j + 1) * dy, base = (idx >> (6 - up_l)) + (i << up_l), sh = ((idx << up_l) >> 1) & 31;
            v = (left[base] * (32 - sh) + left[base + 1] * sh + 16) >> 5;
        } else v = angle == 90 ? above[j] : left[i];
        dst[i * stride + j] = (unsigned short)v;
    }
}

/* Writes the prediction of the block at sample position (x, y) into the plane, reading its decoded neighbours. */
static void av1_predict_intra(const Av1Pred *p, unsigned short *plane, int stride, int x, int y) {
    int abuf[300], lbuf[300], *above = abuf + 16, *left = lbuf + 16;
    int w = p->w, h = p->h, i, j, mid = 1 << (p->depth - 1), limit;
    unsigned short *dst = plane + (size_t)y * stride + x;
    for (i = 0; i < 300; i++) abuf[i] = lbuf[i] = mid;
    if (!p->have_above && p->have_left) for (i = 0; i < w + h; i++) above[i] = dst[-1];
    else if (!p->have_above) for (i = 0; i < w + h; i++) above[i] = mid - 1;
    else {
        limit = x + (p->have_above_right ? 2 * w : w) - 1; if (limit > p->max_x) limit = p->max_x;
        for (i = 0; i < w + h; i++) above[i] = dst[-stride + (x + i < limit ? x + i : limit) - x];
    }
    if (!p->have_left && p->have_above) for (i = 0; i < w + h; i++) left[i] = dst[-stride];
    else if (!p->have_left) for (i = 0; i < w + h; i++) left[i] = mid + 1;
    else {
        limit = y + (p->have_below_left ? 2 * h : h) - 1; if (limit > p->max_y) limit = p->max_y;
        for (i = 0; i < w + h; i++) left[i] = dst[((y + i < limit ? y + i : limit) - y) * stride - 1];
    }
    above[-1] = p->have_above && p->have_left ? dst[-stride - 1] : p->have_above ? dst[-stride] : p->have_left ? dst[-1] : mid;
    left[-1] = above[-1];

    if (p->filter_mode >= 0) {                              /* recursive (filter) intra, 4 x 2 samples at a time */
        int i2, j4, i1, j1, k;
        for (i2 = 0; i2 < h / 2; i2++) for (j4 = 0; j4 < w / 4; j4++) {
            int q[7];
            for (k = 0; k < 7; k++) {
                if (k < 5) q[k] = !i2 ? above[(j4 << 2) + k - 1] : !j4 && !k ? left[(i2 << 1) - 1] : dst[((i2 << 1) - 1) * stride + (j4 << 2) + k - 1];
                else q[k] = !j4 ? left[(i2 << 1) + k - 5] : dst[((i2 << 1) + k - 5) * stride + (j4 << 2) - 1];
            }
            for (i1 = 0; i1 < 2; i1++) for (j1 = 0; j1 < 4; j1++) {
                int r = 0;
                for (k = 0; k < 7; k++) r += av1_Intra_Filter_Taps[p->filter_mode][(i1 << 2) + j1][k] * q[k];
                r = r < 0 ? -((-r + 8) >> 4) : (r + 8) >> 4;
                dst[((i2 << 1) + i1) * stride + (j4 << 2) + j1] = (unsigned short)av1_clip_px(r, p->depth);
            }
        }
    } else if (p->mode >= 1 && p->mode <= 8) {
        av1_pred_directional(p, above, left, dst, stride, x, y);
    } else if (p->mode >= 9 && p->mode <= 11) {
        const unsigned char *wx = av1_sm_weights(p->lw), *wy = av1_sm_weights(p->lh);
        for (i = 0; i < h; i++) for (j = 0; j < w; j++) {
            int v = wy[i] * above[j] + (256 - wy[i]) * left[h - 1], u = wx[j] * left[i] + (256 - wx[j]) * above[w - 1];
            dst[i * stride + j] = (unsigned short)(p->mode == 9 ? (v + u + 256) >> 9 : p->mode == 10 ? (v + 128) >> 8 : (u + 128) >> 8);
        }
    } else if (p->mode == 0) {
        int sum = 0, v = mid;
        if (p->have_left) for (i = 0; i < h; i++) sum += left[i];
        if (p->have_above) for (i = 0; i < w; i++) sum += above[i];
        if (p->have_left && p->have_above) v = (sum + ((w + h) >> 1)) / (w + h);
        else if (p->have_left) v = (sum + (h >> 1)) >> p->lh;
        else if (p->have_above) v = (sum + (w >> 1)) >> p->lw;
        for (i = 0; i < h; i++) for (j = 0; j < w; j++) dst[i * stride + j] = (unsigned short)v;
    } else {                                                /* PAETH */
        for (i = 0; i < h; i++) for (j = 0; j < w; j++) {
            int base = above[j] + left[i] - above[-1];
            int pl = base - left[i], pt = base - above[j], ptl = base - above[-1];
            pl = pl < 0 ? -pl : pl; pt = pt < 0 ? -pt : pt; ptl = ptl < 0 ? -ptl : ptl;
            dst[i * stride + j] = (unsigned short)(pl <= pt && pl <= ptl ? left[i] : pt <= ptl ? above[j] : above[-1]);
        }
    }
}

/* Adds the scaled AC part of the reconstructed luma to the DC prediction already in the chroma block at (x, y).
 * max_w / max_h: how far the block's luma has been decoded. */
static void av1_predict_cfl(const unsigned short *luma, int lstride, unsigned short *dst, int stride, int x, int y, int lw, int lh,
                            int sx, int sy, int alpha, int max_w, int max_h, int depth) {
    int w = 1 << lw, h = 1 << lh, i, j, dx, dy, avg = 0, L[32][32];
    for (i = 0; i < h; i++) {
        int ly = (y + i) << sy; if (ly > max_h - (1 << sy)) ly = max_h - (1 << sy);
        for (j = 0; j < w; j++) {
            int lx = (x + j) << sx, t = 0; if (lx > max_w - (1 << sx)) lx = max_w - (1 << sx);
            for (dy = 0; dy <= sy; dy++) for (dx = 0; dx <= sx; dx++) t += luma[(size_t)(ly + dy) * lstride + lx + dx];
            L[i][j] = t << (3 - sx - sy); avg += L[i][j];
        }
    }
    avg = (avg + (1 << (lw + lh - 1))) >> (lw + lh);
    for (i = 0; i < h; i++) for (j = 0; j < w; j++) {
        unsigned short *p = dst + (size_t)(y + i) * stride + x + j;
        int v = alpha * (L[i][j] - avg);
        v = v < 0 ? -((-v + 32) >> 6) : (v + 32) >> 6;
        *p = (unsigned short)av1_clip_px(*p + v, depth);
    }
}
#endif
