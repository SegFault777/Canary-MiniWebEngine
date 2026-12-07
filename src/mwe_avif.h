/* SPDX-License-Identifier: GPL-3.0-only */
/* MiniWebEngine AVIF, stage 1 (v0.15-f): the HEIF/ISO-BMFF container and the AV1 sequence header.
 * mav_parse() finds the primary image item (meta/pitm/iinf/iloc/iprp/iref), its properties (ispe, irot, imir, clap, pixi, av1C, auxC)
 * and the sequence header OBU, and reports size, bit depth, chroma format and the alpha / grid / transform properties.
 * The AV1 pixel decoder is not written yet (stage 2: frame header, tiles, prediction, transforms, loop filters), so mav_decode()
 * still fails; the point of this stage is that probing is exact and every size field is range-checked.
 * Format knowledge: ISO/IEC 14496-12, ISO/IEC 23008-12 (HEIF), the AVIF specification and the AV1 bitstream specification section 5.5
 * (the AV1 specification is provided by the Alliance for Open Media, see NOTICE.md). Needs mwe_img.h's mu8 / mi_be32. */
#ifndef MWE_AVIF_H
#define MWE_AVIF_H

typedef struct {
    int ok;                       /* 1 once the primary item and its sequence header were found */
    int w, h;                     /* coded size of the primary item (ispe; for a grid the output size) */
    int dw, dh;                   /* size as shown: after clap (crop) and irot (rotation) */
    int rot;                      /* irot: 90 degree steps, anticlockwise */
    int mirror;                   /* imir: 0 none, 1 about a vertical axis (left-right), 2 about a horizontal axis (top-bottom) */
    int cw, ch, cx, cy;           /* clap: crop size and top-left corner inside w x h (0 = no clap) */
    int depth, mono, sx, sy;      /* from the sequence header: bit depth, monochrome, chroma subsampling */
    int profile, still, reduced;  /* seq_profile, still_picture, reduced_still_picture_header */
    int max_w, max_h;             /* max_frame_width / height of the sequence header */
    int cr, tc, mc, range;        /* colour primaries, transfer characteristics, matrix coefficients, full range flag */
    int film_grain;               /* film_grain_params_present */
    int alpha;                    /* an auxiliary alpha item is linked to the primary item */
    int grid, grows, gcols;       /* the primary item is a grid of grows x gcols tiles */
    int seq;                      /* a sequence header was found */
    int primary, nitems;          /* item id of the primary item, number of items */
} MAvif;

/* ---- helpers ---- */
static unsigned mav_u16(const mu8 *p) { return (unsigned)(p[0] << 8 | p[1]); }
static unsigned mav_u32(const mu8 *p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }
static unsigned long long mav_u64(const mu8 *p) { return (unsigned long long)mav_u32(p) << 32 | mav_u32(p + 4); }
static int mav_tag(const mu8 *p, const char *t) { return p[0] == (mu8)t[0] && p[1] == (mu8)t[1] && p[2] == (mu8)t[2] && p[3] == (mu8)t[3]; }

/* one box: header at d[pos..end). Returns the box size, fills type/body/blen; 0 if malformed. */
static int mav_box(const mu8 *d, int pos, int end, const mu8 **type, int *body, int *blen) {
    unsigned long long sz; int hl = 8;
    if (end - pos < 8) return 0;
    sz = mav_u32(d + pos);
    if (sz == 1) { if (end - pos < 16) return 0; sz = mav_u64(d + pos + 8); hl = 16; }
    else if (sz == 0) sz = (unsigned long long)(end - pos);
    if (sz < (unsigned long long)hl || sz > (unsigned long long)(end - pos)) return 0;
    *type = d + pos + 4; *body = pos + hl; *blen = (int)sz - hl;
    return (int)sz;
}

/* ---- AV1 sequence header (specification 5.5), bit reader over a byte range ---- */
typedef struct { const mu8 *d; int n, p, err; } MAbr;
static unsigned mav_bits(MAbr *b, int cnt) {
    unsigned v = 0;
    while (cnt-- > 0) {
        if ((b->p >> 3) >= b->n) { b->err = 1; return v << (cnt + 1); }
        v = v << 1 | (unsigned)((b->d[b->p >> 3] >> (7 - (b->p & 7))) & 1);
        b->p++;
    }
    return v;
}
static unsigned mav_uvlc(MAbr *b) {
    int lz = 0; unsigned v;
    while (!b->err && !mav_bits(b, 1)) { if (++lz >= 32) return 0xffffffffu; }
    if (lz >= 32) return 0xffffffffu;
    v = mav_bits(b, lz);
    return v + (1u << lz) - 1;
}
/* sequence_header_obu( ); false if the data is truncated or uses a reserved value */
static int mav_seqhdr(const mu8 *d, int n, MAvif *o) {
    MAbr b; int i, reduced, timing = 0, dmodel = 0, idisp, opcnt, bufdelay = 0, wb, hb, idnum, high, twelve, desc;
    b.d = d; b.n = n; b.p = 0; b.err = 0;
    o->profile = (int)mav_bits(&b, 3);
    o->still = (int)mav_bits(&b, 1);
    reduced = o->reduced = (int)mav_bits(&b, 1);
    if (o->profile > 2) return 0;
    if (reduced) mav_bits(&b, 5);                       /* seq_level_idx[0] */
    else {
        timing = (int)mav_bits(&b, 1);
        if (timing) {
            mav_bits(&b, 32); mav_bits(&b, 32);
            if (mav_bits(&b, 1)) mav_uvlc(&b);          /* equal_picture_interval: num_ticks_per_picture_minus_1 */
            dmodel = (int)mav_bits(&b, 1);
            if (dmodel) { bufdelay = (int)mav_bits(&b, 5) + 1; mav_bits(&b, 32); mav_bits(&b, 5); mav_bits(&b, 5); }
        }
        idisp = (int)mav_bits(&b, 1);
        opcnt = (int)mav_bits(&b, 5) + 1;
        for (i = 0; i < opcnt && !b.err; i++) {
            int lvl;
            mav_bits(&b, 12);                           /* operating_point_idc */
            lvl = (int)mav_bits(&b, 5);
            if (lvl > 7) mav_bits(&b, 1);               /* seq_tier */
            if (dmodel && mav_bits(&b, 1)) { mav_bits(&b, bufdelay); mav_bits(&b, bufdelay); mav_bits(&b, 1); }
            if (idisp && mav_bits(&b, 1)) mav_bits(&b, 4);
        }
    }
    wb = (int)mav_bits(&b, 4) + 1; hb = (int)mav_bits(&b, 4) + 1;
    o->max_w = (int)mav_bits(&b, wb) + 1; o->max_h = (int)mav_bits(&b, hb) + 1;
    idnum = reduced ? 0 : (int)mav_bits(&b, 1);
    if (idnum) { mav_bits(&b, 4); mav_bits(&b, 3); }
    mav_bits(&b, 3);                                    /* use_128x128_superblock, enable_filter_intra, enable_intra_edge_filter */
    if (!reduced) {
        int oh, sct, scf;
        mav_bits(&b, 4);                                /* interintra, masked compound, warped motion, dual filter */
        oh = (int)mav_bits(&b, 1);
        if (oh) mav_bits(&b, 2);                        /* jnt_comp, ref_frame_mvs */
        sct = (int)mav_bits(&b, 1);                     /* seq_choose_screen_content_tools */
        scf = sct ? 2 : (int)mav_bits(&b, 1);
        if (scf > 0) { if (!mav_bits(&b, 1)) mav_bits(&b, 1); }   /* seq_choose_integer_mv / seq_force_integer_mv */
        if (oh) mav_bits(&b, 3);                        /* order_hint_bits_minus_1 */
    }
    mav_bits(&b, 3);                                    /* enable_superres, enable_cdef, enable_restoration */
    /* color_config( ) */
    high = (int)mav_bits(&b, 1);
    if (o->profile == 2 && high) { twelve = (int)mav_bits(&b, 1); o->depth = twelve ? 12 : 10; }
    else o->depth = high ? 10 : 8;
    o->mono = o->profile == 1 ? 0 : (int)mav_bits(&b, 1);
    desc = (int)mav_bits(&b, 1);
    if (desc) { o->cr = (int)mav_bits(&b, 8); o->tc = (int)mav_bits(&b, 8); o->mc = (int)mav_bits(&b, 8); }
    else { o->cr = 2; o->tc = 2; o->mc = 2; }          /* unspecified */
    if (o->mono) { o->range = (int)mav_bits(&b, 1); o->sx = o->sy = 1; }
    else if (o->cr == 1 && o->tc == 13 && o->mc == 0) { o->range = 1; o->sx = o->sy = 0; }   /* BT.709, sRGB, identity */
    else {
        o->range = (int)mav_bits(&b, 1);
        if (o->profile == 0) { o->sx = o->sy = 1; }
        else if (o->profile == 1) { o->sx = o->sy = 0; }
        else if (o->depth == 12) { o->sx = (int)mav_bits(&b, 1); o->sy = o->sx ? (int)mav_bits(&b, 1) : 0; }
        else { o->sx = 1; o->sy = 0; }
        if (o->sx && o->sy) mav_bits(&b, 2);            /* chroma_sample_position */
    }
    if (!o->mono) mav_bits(&b, 1);                      /* separate_uv_delta_q */
    o->film_grain = (int)mav_bits(&b, 1);
    return !b.err;
}

/* walks the OBUs of an item (or of an av1C configOBUs field) and parses the first sequence header; 1 if found */
static int mav_find_seq(const mu8 *d, int n, MAvif *o) {
    int p = 0;
    while (p < n) {
        int type = (d[p] >> 3) & 15, ext = (d[p] >> 2) & 1, has = (d[p] >> 1) & 1, sz, q = p + 1 + ext, k;
        if (d[p] & 0x80) return 0;                      /* forbidden bit */
        if (q > n) return 0;
        if (has) {
            unsigned long long v = 0;
            for (k = 0; k < 8; k++) {
                if (q >= n) return 0;
                v |= (unsigned long long)(d[q] & 0x7f) << (7 * k);
                if (!(d[q++] & 0x80)) break;
            }
            if (v > (unsigned long long)(n - q)) return 0;
            sz = (int)v;
        } else sz = n - q;
        if (type == 1) return mav_seqhdr(d + q, sz, o) ? (o->seq = 1) : 0;
        p = q + sz;
    }
    return 0;
}

/* ---- the container ---- */
#define MAV_PROPS 64
typedef struct { const mu8 *type; int body, blen; } MAProp;
typedef struct { int id; unsigned long long off, len; int method, nextents; int ext0; } MAItem;   /* ext0: position of the first extent's data */

static int mav_ipma_find(const mu8 *d, int body, int blen, int id, int *idx, int maxidx) {   /* property indexes (1-based) of item id; returns their count */
    int ver, flags, cnt, p = body + 4, end = body + blen, i, k, found = 0;
    if (blen < 8) return 0;
    ver = d[body]; flags = (d[body + 1] << 16) | (d[body + 2] << 8) | d[body + 3];
    cnt = (int)mav_u32(d + p); p += 4;
    for (i = 0; i < cnt; i++) {
        int item, na;
        if (p + (ver >= 1 ? 5 : 3) > end) return found;
        item = ver >= 1 ? (int)mav_u32(d + p) : (int)mav_u16(d + p); p += ver >= 1 ? 4 : 2;
        na = d[p++];
        for (k = 0; k < na; k++) {
            int v;
            if (flags & 1) { if (p + 2 > end) return found; v = (int)mav_u16(d + p) & 0x7fff; p += 2; }
            else { if (p + 1 > end) return found; v = d[p] & 0x7f; p++; }
            if (item == id && found < maxidx) idx[found++] = v;
        }
        if (item == id) return found;
    }
    return found;
}

/* location of an item's data in the file (one extent in the file or in idat); 0 if it is stored differently */
static int mav_item_data(const mu8 *d, int n, int ilocb, int ilocl, int idatb, int idatl, int id, int *off, int *len) {
    int ver, p, end, osz, lsz, bsz, isz, cnt, i, k;
    if (ilocl < 8) return 0;
    ver = d[ilocb]; p = ilocb + 4; end = ilocb + ilocl;
    osz = d[p] >> 4; lsz = d[p] & 15; bsz = d[p + 1] >> 4; isz = ver >= 1 ? (d[p + 1] & 15) : 0; p += 2;
    if (p + (ver < 2 ? 2 : 4) > end) return 0;
    cnt = ver < 2 ? (int)mav_u16(d + p) : (int)mav_u32(d + p); p += ver < 2 ? 2 : 4;
    for (i = 0; i < cnt; i++) {
        int item, method = 0, ne;
        unsigned long long base = 0;
        if (p + (ver < 2 ? 2 : 4) > end) return 0;
        item = ver < 2 ? (int)mav_u16(d + p) : (int)mav_u32(d + p); p += ver < 2 ? 2 : 4;
        if (ver >= 1) { if (p + 2 > end) return 0; method = d[p + 1] & 15; p += 2; }
        p += 2;                                            /* data_reference_index */
        if (p + bsz + 2 > end) return 0;
        for (k = 0; k < bsz; k++) base = base << 8 | d[p + k];
        p += bsz;
        ne = (int)mav_u16(d + p); p += 2;
        if (item == id && ne == 1 && method <= 1) {
            unsigned long long eo = 0, el = 0, a;
            if (p + isz + osz + lsz > end) return 0;
            p += isz;
            for (k = 0; k < osz; k++) eo = eo << 8 | d[p + k];
            p += osz;
            for (k = 0; k < lsz; k++) el = el << 8 | d[p + k];
            a = base + eo;
            if (method == 1) { if (a + el > (unsigned long long)idatl) return 0; *off = idatb + (int)a; }
            else { if (a + el > (unsigned long long)n) return 0; *off = (int)a; }
            *len = (int)el;
            return 1;
        }
        { int stride = isz + osz + lsz; if (p + ne * stride > end) return 0; p += ne * stride; }
    }
    return 0;
}

static int mav_parse(const mu8 *d, int n, MAvif *o) {
    int p = 0, mb = -1, ml = 0, sz, body, blen, nbrand, i, ftyp = 0;
    const mu8 *ty;
    int pitm = 0, iinfb = -1, iinfl = 0, ilocb = -1, ilocl = 0, iprpb = -1, iprpl = 0, irefb = -1, irefl = 0, idatb = -1, idatl = 0;
    int ipcob = -1, ipcol = 0, ipmab = -1, ipmal = 0;
    int idx[MAV_PROPS], nidx, itype = 0, hasav01 = 0;
    for (i = 0; i < (int)sizeof(*o); i++) ((mu8 *)o)[i] = 0;
    if (n < 16) return 0;
    /* ftyp: avif / avis, or a compatible brand list that contains one of them */
    sz = mav_box(d, 0, n, &ty, &body, &blen);
    if (!sz || !mav_tag(ty, "ftyp") || blen < 8) return 0;
    if (mav_tag(d + body, "avif") || mav_tag(d + body, "avis")) ftyp = 1;
    nbrand = (blen - 8) / 4;
    for (i = 0; i < nbrand; i++) if (mav_tag(d + body + 8 + 4 * i, "avif") || mav_tag(d + body + 8 + 4 * i, "avis")) ftyp = 1;
    if (!ftyp) return 0;
    for (p = sz; p < n;) {
        sz = mav_box(d, p, n, &ty, &body, &blen);
        if (!sz) break;
        if (mav_tag(ty, "meta")) { mb = body + 4; ml = blen - 4; break; }
        p += sz;
    }
    if (mb < 0 || ml < 8) return 0;
    for (p = mb; p < mb + ml;) {
        sz = mav_box(d, p, mb + ml, &ty, &body, &blen);
        if (!sz) break;
        if (mav_tag(ty, "pitm") && blen >= 6) pitm = d[body] == 0 ? (int)mav_u16(d + body + 4) : blen >= 8 ? (int)mav_u32(d + body + 4) : 0;
        else if (mav_tag(ty, "iinf")) { iinfb = body; iinfl = blen; }
        else if (mav_tag(ty, "iloc")) { ilocb = body; ilocl = blen; }
        else if (mav_tag(ty, "iprp")) { iprpb = body; iprpl = blen; }
        else if (mav_tag(ty, "iref")) { irefb = body; irefl = blen; }
        else if (mav_tag(ty, "idat")) { idatb = body; idatl = blen; }
        p += sz;
    }
    if (!pitm || iinfb < 0 || ilocb < 0 || iprpb < 0) return 0;
    o->primary = pitm;
    /* iinf: the type of every item (the primary one decides between a coded image and a grid) */
    {
        int ver = d[iinfb], cnt, q = iinfb + 4;
        if (iinfl < 6) return 0;
        cnt = ver == 0 ? (int)mav_u16(d + q) : iinfl >= 8 ? (int)mav_u32(d + q) : 0; q += ver == 0 ? 2 : 4;
        o->nitems = cnt;
        for (i = 0; i < cnt && q < iinfb + iinfl; i++) {
            int s2, b2, l2; const mu8 *t2;
            s2 = mav_box(d, q, iinfb + iinfl, &t2, &b2, &l2);
            if (!s2) break;
            if (mav_tag(t2, "infe") && l2 >= 12 && d[b2] >= 2) {
                int id = d[b2] == 2 ? (int)mav_u16(d + b2 + 4) : (int)mav_u32(d + b2 + 4), tp = b2 + (d[b2] == 2 ? 8 : 10);
                if (tp + 4 <= b2 + l2 && id == pitm) {
                    if (mav_tag(d + tp, "av01")) itype = 1, hasav01 = 1;
                    else if (mav_tag(d + tp, "grid")) itype = 2;
                }
            }
            q += s2;
        }
    }
    if (!itype) return 0;
    /* iprp: ipco (property boxes) and ipma (which items own which) */
    for (p = iprpb; p < iprpb + iprpl;) {
        sz = mav_box(d, p, iprpb + iprpl, &ty, &body, &blen);
        if (!sz) break;
        if (mav_tag(ty, "ipco")) { ipcob = body; ipcol = blen; }
        else if (mav_tag(ty, "ipma")) { ipmab = body; ipmal = blen; }
        p += sz;
    }
    if (ipcob < 0 || ipmab < 0) return 0;
    nidx = mav_ipma_find(d, ipmab, ipmal, pitm, idx, MAV_PROPS);
    {
        int pos = ipcob, k = 0, ispe = 0;
        for (; pos < ipcob + ipcol; k++) {
            int j, mine = 0, s2, b2, l2; const mu8 *t2;
            s2 = mav_box(d, pos, ipcob + ipcol, &t2, &b2, &l2);
            if (!s2) break;
            for (j = 0; j < nidx; j++) if (idx[j] == k + 1) mine = 1;
            if (mine) {
                if (mav_tag(t2, "ispe") && l2 >= 12 && !ispe) { o->w = (int)mav_u32(d + b2 + 4); o->h = (int)mav_u32(d + b2 + 8); ispe = 1; }
                else if (mav_tag(t2, "irot") && l2 >= 1) o->rot = d[b2] & 3;
                else if (mav_tag(t2, "imir") && l2 >= 1) o->mirror = 1 + (d[b2] & 1);
                else if (mav_tag(t2, "clap") && l2 >= 32) {
                    int wn = (int)mav_u32(d + b2), wd = (int)mav_u32(d + b2 + 4), hn = (int)mav_u32(d + b2 + 8), hd = (int)mav_u32(d + b2 + 12);
                    int xn = (int)mav_u32(d + b2 + 16), xd = (int)mav_u32(d + b2 + 20), yn = (int)mav_u32(d + b2 + 24), yd = (int)mav_u32(d + b2 + 28);
                    if (wd > 0 && hd > 0 && xd > 0 && yd > 0 && wn > 0 && hn > 0) {
                        o->cw = wn / wd; o->ch = hn / hd;
                        /* top-left = (image size - clean size) / 2 + offset (offsets are signed fractions) */
                        o->cx = -1; o->cy = -1;
                        o->cx = (o->w - o->cw) / 2 + (int)((long long)(int)xn / xd);
                        o->cy = (o->h - o->ch) / 2 + (int)((long long)(int)yn / yd);
                    }
                }
                else if (mav_tag(t2, "av1C") && l2 >= 4 && !o->seq) mav_find_seq(d + b2 + 4, l2 - 4, o);
            }
            pos += s2;
        }
        if (!ispe) return 0;
    }
    /* the item's own data: the sequence header sits in the first OBUs (also in av1C, handled above) */
    if (hasav01 && !o->seq) {
        int off, len;
        if (mav_item_data(d, n, ilocb, ilocl, idatb, idatl, pitm, &off, &len)) mav_find_seq(d + off, len, o);
    }
    if (itype == 2) {                                    /* grid: rows, columns and output size come from the item data */
        int off, len;
        o->grid = 1;
        if (!mav_item_data(d, n, ilocb, ilocl, idatb, idatl, pitm, &off, &len) || len < 8 || d[off] != 0) return 0;
        {
            int big = d[off + 1] & 1;
            o->grows = d[off + 2] + 1; o->gcols = d[off + 3] + 1;
            if (big) { if (len < 12) return 0; o->w = (int)mav_u32(d + off + 4); o->h = (int)mav_u32(d + off + 8); }
            else { o->w = (int)mav_u16(d + off + 4); o->h = (int)mav_u16(d + off + 6); }
        }
        if (!o->seq && irefb >= 0) {                     /* the sequence header of the first tile */
            int ver = d[irefb], q = irefb + 4;
            while (q < irefb + irefl) {
                int s2, b2, l2; const mu8 *t2;
                s2 = mav_box(d, q, irefb + irefl, &t2, &b2, &l2);
                if (!s2) break;
                if (mav_tag(t2, "dimg") && l2 >= (ver ? 10 : 6)) {
                    int from = ver ? (int)mav_u32(d + b2) : (int)mav_u16(d + b2), cnt = (int)mav_u16(d + b2 + (ver ? 4 : 2)), first = ver ? (int)mav_u32(d + b2 + 6) : (int)mav_u16(d + b2 + 4);
                    if (from == pitm && cnt > 0) {
                        int off2, len2, nid[MAV_PROPS], nn, pos = ipcob, k = 0;
                        if (mav_item_data(d, n, ilocb, ilocl, idatb, idatl, first, &off2, &len2)) mav_find_seq(d + off2, len2, o);
                        if (!o->seq) {                   /* or the av1C of the tile */
                            nn = mav_ipma_find(d, ipmab, ipmal, first, nid, MAV_PROPS);
                            for (; pos < ipcob + ipcol && !o->seq; k++) {
                                int j, mine = 0, s3, b3, l3; const mu8 *t3;
                                s3 = mav_box(d, pos, ipcob + ipcol, &t3, &b3, &l3);
                                if (!s3) break;
                                for (j = 0; j < nn; j++) if (nid[j] == k + 1) mine = 1;
                                if (mine && mav_tag(t3, "av1C") && l3 >= 4) mav_find_seq(d + b3 + 4, l3 - 4, o);
                                pos += s3;
                            }
                        }
                    }
                }
                q += s2;
            }
        }
    }
    /* alpha: an item that points at the primary one with an 'auxl' reference and has an alpha auxC property */
    if (irefb >= 0) {
        int ver = d[irefb], q = irefb + 4;
        while (q < irefb + irefl) {
            int s2, b2, l2; const mu8 *t2;
            s2 = mav_box(d, q, irefb + irefl, &t2, &b2, &l2);
            if (!s2) break;
            if (mav_tag(t2, "auxl") && l2 >= (ver ? 10 : 6)) {
                int cnt = (int)mav_u16(d + b2 + (ver ? 4 : 2)), k, to;
                for (k = 0; k < cnt; k++) {
                    int at = b2 + (ver ? 6 : 4) + k * (ver ? 4 : 2);
                    if (at + (ver ? 4 : 2) > b2 + l2) break;
                    to = ver ? (int)mav_u32(d + at) : (int)mav_u16(d + at);
                    if (to == pitm) o->alpha = 1;
                }
            }
            q += s2;
        }
    }
    if (o->w < 1 || o->h < 1 || o->w > MI_MAXDIM || o->h > MI_MAXDIM || !o->seq) return 0;
    /* shown size: clean aperture first, then the rotation */
    o->dw = o->w; o->dh = o->h;
    if (o->cw > 0 && o->ch > 0) {
        if (o->cx < 0 || o->cy < 0 || o->cx + o->cw > o->w || o->cy + o->ch > o->h) { o->cw = o->ch = o->cx = o->cy = 0; }
        else { o->dw = o->cw; o->dh = o->ch; }
    }
    if (o->rot & 1) { int t = o->dw; o->dw = o->dh; o->dh = t; }
    o->ok = 1;
    return 1;
}

/* quick test used by the format probe: an AVIF file's size as shown */
static int mi_avif_info(const mu8 *d, int n, int *w, int *h) {
    MAvif a;
    if (!mav_parse(d, n, &a)) return 0;
    *w = a.dw; *h = a.dh;
    return 1;
}
/* stage 2 will decode the AV1 still picture; until then AVIF files are recognised but not drawn */
static int mi_avif(const mu8 *d, int n, unsigned *out, int w, int h) { (void)d; (void)n; (void)out; (void)w; (void)h; return 0; }

#endif
