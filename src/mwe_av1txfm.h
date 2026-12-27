/* SPDX-License-Identifier: GPL-3.0-only */
/* AV1 one-dimensional inverse transforms (7.13.2). The step numbers in the comments are the specification's.
 * Include after mwe_av1.h. `r` is the intermediate clamping range in bits. Products are 64-bit so a damaged stream cannot
 * overflow. */
#ifndef MWE_AV1TXFM_H
#define MWE_AV1TXFM_H

static int av1_brev(int bits, int x) { int t = 0, i; for (i = 0; i < bits; i++) t += ((x >> i) & 1) << (bits - 1 - i); return t; }
static int av1_cos128(int a) {
    a &= 255;
    return a <= 64 ? av1_Cos128_Lookup[a] : a <= 128 ? -av1_Cos128_Lookup[128 - a] : a <= 192 ? -av1_Cos128_Lookup[a - 128] : av1_Cos128_Lookup[256 - a];
}
static int av1_r12(long long x) { return (int)((x + 2048) >> 12); }

/* butterfly rotation B( a, b, angle, flip ) */
static void av1_b(int *t, int a, int b, int angle, int flip) {
    long long c = av1_cos128(angle), s = av1_cos128(angle - 64);
    int x = av1_r12(t[a] * c - t[b] * s), y = av1_r12(t[a] * s + t[b] * c);
    t[a] = flip ? y : x; t[b] = flip ? x : y;
}
/* Hadamard rotation H( a, b, flip, r ) */
static void av1_h(int *t, int a, int b, int flip, int r) {
    long long x, y, lo = -((long long)1 << (r - 1)), hi = -lo - 1, u, v;
    if (flip) { int k = a; a = b; b = k; }
    x = t[a]; y = t[b]; u = x + y; v = x - y;
    t[a] = (int)(u < lo ? lo : u > hi ? hi : u); t[b] = (int)(v < lo ? lo : v > hi ? hi : v);
}

#define AV1_FOR(v, n) for (v = 0; v < (n); v++)
static void av1_idct(int *T, int n, int r) {                 /* length 1 << n, 2 <= n <= 6 */
    int copy[64], i, j;
    memcpy(copy, T, sizeof(int) << n);
    AV1_FOR(i, 1 << n) T[i] = copy[av1_brev(n, i)];
    if (n == 6) AV1_FOR(i, 16) av1_b(T, 32 + i, 63 - i, 63 - 4 * av1_brev(4, i), 0);                       /* 2 */
    if (n >= 5) AV1_FOR(i, 8) av1_b(T, 16 + i, 31 - i, 6 + (av1_brev(3, 7 - i) << 3), 0);                  /* 3 */
    if (n == 6) AV1_FOR(i, 16) av1_h(T, 32 + i * 2, 33 + i * 2, i & 1, r);                                 /* 4 */
    if (n >= 4) AV1_FOR(i, 4) av1_b(T, 8 + i, 15 - i, 12 + (av1_brev(2, 3 - i) << 4), 0);                  /* 5 */
    if (n >= 5) AV1_FOR(i, 8) av1_h(T, 16 + 2 * i, 17 + 2 * i, i & 1, r);                                  /* 6 */
    if (n == 6) AV1_FOR(i, 4) AV1_FOR(j, 2) av1_b(T, 62 - i * 4 - j, 33 + i * 4 + j, 60 - 16 * av1_brev(2, i) + 64 * j, 1);  /* 7 */
    if (n >= 3) AV1_FOR(i, 2) av1_b(T, 4 + i, 7 - i, 56 - 32 * i, 0);                                      /* 8 */
    if (n >= 4) AV1_FOR(i, 4) av1_h(T, 8 + 2 * i, 9 + 2 * i, i & 1, r);                                    /* 9 */
    if (n >= 5) AV1_FOR(i, 2) AV1_FOR(j, 2) av1_b(T, 30 - 4 * i - j, 17 + 4 * i + j, 24 + (j << 6) + ((1 - i) << 5), 1);     /* 10 */
    if (n == 6) AV1_FOR(i, 8) AV1_FOR(j, 2) av1_h(T, 32 + i * 4 + j, 35 + i * 4 - j, i & 1, r);            /* 11 */
    AV1_FOR(i, 2) av1_b(T, 2 * i, 2 * i + 1, 32 + 16 * i, 1 - i);                                          /* 12 */
    if (n >= 3) AV1_FOR(i, 2) av1_h(T, 4 + 2 * i, 5 + 2 * i, i, r);                                        /* 13 */
    if (n >= 4) AV1_FOR(i, 2) av1_b(T, 14 - i, 9 + i, 48 + 64 * i, 1);                                     /* 14 */
    if (n >= 5) AV1_FOR(i, 4) AV1_FOR(j, 2) av1_h(T, 16 + 4 * i + j, 19 + 4 * i - j, i & 1, r);            /* 15 */
    if (n == 6) AV1_FOR(i, 2) AV1_FOR(j, 4) av1_b(T, 61 - i * 8 - j, 34 + i * 8 + j, 56 - i * 32 + (j >> 1) * 64, 1);        /* 16 */
    AV1_FOR(i, 2) av1_h(T, i, 3 - i, 0, r);                                                                /* 17 */
    if (n >= 3) av1_b(T, 6, 5, 32, 1);                                                                     /* 18 */
    if (n >= 4) AV1_FOR(i, 2) AV1_FOR(j, 2) av1_h(T, 8 + 4 * i + j, 11 + 4 * i - j, i, r);                 /* 19 */
    if (n >= 5) AV1_FOR(i, 4) av1_b(T, 29 - i, 18 + i, 48 + (i >> 1) * 64, 1);                             /* 20 */
    if (n == 6) AV1_FOR(i, 4) AV1_FOR(j, 4) av1_h(T, 32 + 8 * i + j, 39 + 8 * i - j, i & 1, r);            /* 21 */
    if (n >= 3) AV1_FOR(i, 4) av1_h(T, i, 7 - i, 0, r);                                                    /* 22 */
    if (n >= 4) AV1_FOR(i, 2) av1_b(T, 13 - i, 10 + i, 32, 1);                                             /* 23 */
    if (n >= 5) AV1_FOR(i, 2) AV1_FOR(j, 4) av1_h(T, 16 + i * 8 + j, 23 + i * 8 - j, i, r);                /* 24 */
    if (n == 6) AV1_FOR(i, 8) av1_b(T, 59 - i, 36 + i, i < 4 ? 48 : 112, 1);                               /* 25 */
    if (n >= 4) AV1_FOR(i, 8) av1_h(T, i, 15 - i, 0, r);                                                   /* 26 */
    if (n >= 5) AV1_FOR(i, 4) av1_b(T, 27 - i, 20 + i, 32, 1);                                             /* 27 */
    if (n == 6) AV1_FOR(i, 8) { av1_h(T, 32 + i, 47 - i, 0, r); av1_h(T, 48 + i, 63 - i, 1, r); }          /* 28 */
    if (n >= 5) AV1_FOR(i, 16) av1_h(T, i, 31 - i, 0, r);                                                  /* 29 */
    if (n == 6) AV1_FOR(i, 8) av1_b(T, 55 - i, 40 + i, 32, 1);                                             /* 30 */
    if (n == 6) AV1_FOR(i, 32) av1_h(T, i, 63 - i, 0, r);                                                  /* 31 */
}

static void av1_iadst4(int *T) {
    long long s0 = 1321 * (long long)T[0], s1 = 2482 * (long long)T[0], s2 = 3344 * (long long)T[1], s3 = 3803 * (long long)T[2],
            s4 = 1321 * (long long)T[2], s5 = 2482 * (long long)T[3], s6 = 3803 * (long long)T[3], b7 = (long long)T[0] - T[2] + T[3], x3;
    s0 += s3; s1 -= s4; s3 = s2; s2 = 3344 * b7; s0 += s5; s1 -= s6; x3 = s0 + s1 - s3;
    T[0] = av1_r12(s0 + s3); T[1] = av1_r12(s1 + s3); T[2] = av1_r12(s2); T[3] = av1_r12(x3);
}

static void av1_adst_in(int *T, int n0) {
    int copy[16], i;
    memcpy(copy, T, sizeof(int) * n0);
    AV1_FOR(i, n0) T[i] = copy[(i & 1) ? i - 1 : n0 - i - 1];
}
static void av1_adst_out(int *T, int n) {
    int copy[16], i;
    memcpy(copy, T, sizeof(int) << n);
    AV1_FOR(i, 1 << n) {
        int a = (i >> 3) & 1, b = ((i >> 2) & 1) ^ a, c = ((i >> 1) & 1) ^ ((i >> 2) & 1), d = (i & 1) ^ ((i >> 1) & 1);
        int v = copy[((d << 3) | (c << 2) | (b << 1) | a) >> (4 - n)];
        T[i] = (i & 1) ? -v : v;
    }
}
static void av1_iadst8(int *T, int r) {
    int i, j;
    av1_adst_in(T, 8);
    AV1_FOR(i, 4) av1_b(T, 2 * i, 2 * i + 1, 60 - 16 * i, 1);
    AV1_FOR(i, 4) av1_h(T, i, 4 + i, 0, r);
    AV1_FOR(i, 2) av1_b(T, 4 + 3 * i, 5 + i, 48 - 32 * i, 1);
    AV1_FOR(i, 2) AV1_FOR(j, 2) av1_h(T, 4 * j + i, 2 + 4 * j + i, 0, r);
    AV1_FOR(i, 2) av1_b(T, 2 + 4 * i, 3 + 4 * i, 32, 1);
    av1_adst_out(T, 3);
}
static void av1_iadst16(int *T, int r) {
    int i, j;
    av1_adst_in(T, 16);
    AV1_FOR(i, 8) av1_b(T, 2 * i, 2 * i + 1, 62 - 8 * i, 1);
    AV1_FOR(i, 8) av1_h(T, i, 8 + i, 0, r);
    AV1_FOR(i, 2) { av1_b(T, 8 + 2 * i, 9 + 2 * i, 56 - 32 * i, 1); av1_b(T, 13 + 2 * i, 12 + 2 * i, 8 + 32 * i, 1); }
    AV1_FOR(i, 4) AV1_FOR(j, 2) av1_h(T, 8 * j + i, 4 + 8 * j + i, 0, r);
    AV1_FOR(i, 2) AV1_FOR(j, 2) av1_b(T, 4 + 8 * j + 3 * i, 5 + 8 * j + i, 48 - 32 * i, 1);
    AV1_FOR(i, 2) AV1_FOR(j, 4) av1_h(T, 4 * j + i, 2 + 4 * j + i, 0, r);
    AV1_FOR(i, 4) av1_b(T, 2 + 4 * i, 3 + 4 * i, 32, 1);
    av1_adst_out(T, 4);
}
static void av1_iadst(int *T, int n, int r) { if (n == 2) av1_iadst4(T); else if (n == 3) av1_iadst8(T, r); else av1_iadst16(T, r); }

static void av1_iidentity(int *T, int n) {                   /* 2 <= n <= 5 */
    int i;
    AV1_FOR(i, 1 << n)
        T[i] = n == 2 ? av1_r12(T[i] * (long long)5793) : n == 3 ? T[i] * 2 : n == 4 ? av1_r12(T[i] * (long long)11586) : T[i] * 4;
}

static void av1_iwht4(int *T, int shift) {                   /* lossless blocks */
    int a = T[0] >> shift, c = T[1] >> shift, d = T[2] >> shift, b = T[3] >> shift, e;
    a += c; d -= b; e = (a - d) >> 1; b = e - b; c = e - c; a -= b; d += c;
    T[0] = a; T[1] = b; T[2] = c; T[3] = d;
}
#undef AV1_FOR
#endif
