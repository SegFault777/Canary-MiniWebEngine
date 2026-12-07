#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Builds the AVIF samples in tests/avif/data (needs ffmpeg with libaom once; the samples are committed, so the tests do not need it).
# The AV1 payloads come from ffmpeg; the HEIF container is assembled here so that every property (irot, imir, clap, grid, alpha, iloc
# variants, 64-bit and open-ended boxes) can be set freely. manifest.txt: name, then the values tests/avif/probe.c must print.
import os, struct, subprocess, sys
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data')
os.makedirs(D, exist_ok=True)
def box(t, body, big=False, open_end=False):
    if big: return struct.pack('>I4sQ', 1, t, 16 + len(body)) + body
    if open_end: return struct.pack('>I4s', 0, t) + body
    return struct.pack('>I4s', 8 + len(body), t) + body
def full(t, ver, flags, body): return box(t, struct.pack('>I', ver << 24 | flags) + body)
def obus(raw):
    p, out = 0, []
    while p < len(raw):
        h = raw[p]; typ = (h >> 3) & 15; ext = (h >> 2) & 1; q = p + 1 + ext
        n = 0; sh = 0
        while True:
            b = raw[q]; q += 1; n |= (b & 0x7f) << sh; sh += 7
            if not b & 0x80: break
        out.append((typ, raw[p:q + n], raw[q:q + n])); p = q + n
    return out
def payload(pix, w, h, extra=()):
    f = '/tmp/_mkavif.obu'
    subprocess.check_call(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'testsrc2=size=%dx%d' % (w, h), '-frames:v', '1', '-c:v', 'libaom-av1',
                           '-still-picture', '1', '-cpu-used', '8', '-pix_fmt', pix, *extra, '-f', 'obu', f])
    o = obus(open(f, 'rb').read())
    seq = [x for x in o if x[0] == 1][0]
    keep = b''.join(x[1] for x in o if x[0] in (1, 6, 3, 4))      # sequence header, frame / frame header / tile group; no temporal delimiter
    return seq, keep
def build(seq, data, w, h, props=(), iloc_ver=1, use_idat=False, grid=None, alpha=False, big_mdat=False, open_mdat=False, no_av1c=False):
    # properties: ispe 1, av1C 2, pixi 3, then caller's; alpha item gets its own auxC
    ispe = full(b'ispe', 0, 0, struct.pack('>II', w, h))
    av1c = box(b'av1C', bytes([0x81, 0, 0, 0]) + seq[1])
    pixi = full(b'pixi', 0, 0, bytes([3, 8, 8, 8]))
    plist = [ispe, pixi] + ([] if no_av1c else [av1c]) + list(props)
    items = []                                                   # (id, type, payload bytes, [property indexes 1-based])
    if grid:
        rows, cols, ow, oh = grid
        gd = struct.pack('>BBBBHH', 0, 0, rows - 1, cols - 1, ow, oh)
        tiles = list(range(2, 2 + rows * cols))
        items.append((1, b'grid', gd, [])); 
        for t in tiles: items.append((t, b'av01', data, [1, 2, 3][:2 + (0 if no_av1c else 1)]))
    else:
        items.append((1, b'av01', data, []))
    aux = None
    if alpha:
        auxc = full(b'auxC', 0, 0, b'urn:mpeg:mpegB:cicp:systems:auxiliary:alpha\x00')
        plist.append(auxc); aux = len(plist)
        items.append((max(i[0] for i in items) + 1, b'av01', data, []))
    # property association: the primary item (id 1) owns every property in props order; tiles share ispe/pixi/av1C; alpha item ispe + auxC
    nbase = 2 + (0 if no_av1c else 1)
    ipma_entries = []
    for (iid, typ, pl, _) in items:
        if iid == 1:
            idxs = list(range(1, len(plist) + 1)) if not alpha else [i for i in range(1, len(plist) + 1) if i != aux]
            if grid: idxs = [1, 2] + [i for i in range(nbase + 1, len(plist) + 1) if i != aux]
        elif alpha and iid == max(x[0] for x in items): idxs = [1, aux]
        else: idxs = list(range(1, nbase + 1))
        ipma_entries.append((iid, idxs))
    ipma = full(b'ipma', 0, 0, struct.pack('>I', len(ipma_entries)) + b''.join(struct.pack('>HB', i, len(x)) + bytes(x) for i, x in ipma_entries))
    ipco = box(b'ipco', b''.join(plist))
    iprp = box(b'iprp', ipco + ipma)
    iinf = full(b'iinf', 0, 0, struct.pack('>H', len(items)) + b''.join(full(b'infe', 2, 0, struct.pack('>HH4s', i, 0, t) + b'\x00') for i, t, _, _ in items))
    irefs = b''
    if grid: irefs += box(b'dimg', struct.pack('>HH', 1, len(tiles)) + b''.join(struct.pack('>H', t) for t in tiles))
    if alpha: irefs += box(b'auxl', struct.pack('>HHH', items[-1][0], 1, 1))
    iref = full(b'iref', 0, 0, irefs) if irefs else b''
    hdlr = full(b'hdlr', 0, 0, struct.pack('>I4s12s', 0, b'pict', b'') + b'\x00')
    pitm = full(b'pitm', 0, 0, struct.pack('>H', 1))
    # data layout: [idat for the primary item if use_idat] + mdat with the rest
    def iloc_for(offs):
        osz = lsz = 4
        hdr = bytes([osz << 4 | lsz, 0]) if iloc_ver == 0 else bytes([osz << 4 | lsz, 0])
        body = hdr + (struct.pack('>H', len(items)) if iloc_ver < 2 else struct.pack('>I', len(items)))
        for (iid, typ, pl, _), (m, off) in zip(items, offs):
            body += (struct.pack('>H', iid) if iloc_ver < 2 else struct.pack('>I', iid))
            if iloc_ver >= 1: body += struct.pack('>H', m)
            body += struct.pack('>H', 0) + struct.pack('>H', 1) + struct.pack('>II', off, len(pl))
        return full(b'iloc', iloc_ver, 0, body)
    idat_body = items[0][2] if use_idat else b''
    idat = box(b'idat', idat_body) if use_idat else b''
    ftyp = box(b'ftyp', b'avif' + struct.pack('>I', 0) + b'avifmif1miaf')
    def meta_for(offs): return full(b'meta', 0, 0, hdlr + pitm + iloc_for(offs) + iinf + iref + iprp + idat)
    dummy = [(0, 0)] * len(items)
    msize = len(ftyp) + len(meta_for(dummy))
    offs, mdat_body, pos = [], b'', 0
    mhdr = 16 if big_mdat else 8
    for k, (iid, typ, pl, _) in enumerate(items):
        if k == 0 and use_idat: offs.append((1, 0)); continue
        offs.append((0, msize + mhdr + pos)); mdat_body += pl; pos += len(pl)
    return ftyp + meta_for(offs) + box(b'mdat', mdat_body, big=big_mdat, open_end=open_mdat)
manifest = []
def emit(name, blob, **exp):
    open(os.path.join(D, name + '.avif'), 'wb').write(blob)
    manifest.append((name, exp))
# real files from ffmpeg's muxer: formats and sizes
for name, pix, w, h, depth, mono, sx, sy in [
        ('yuv420', 'yuv420p', 64, 48, 8, 0, 1, 1), ('yuv444', 'yuv444p', 33, 17, 8, 0, 0, 0), ('yuv422', 'yuv422p', 40, 30, 8, 0, 1, 0),
        ('gray', 'gray', 50, 30, 8, 1, 1, 1), ('yuv420_10', 'yuv420p10le', 48, 32, 10, 0, 1, 1), ('yuv444_10', 'yuv444p10le', 16, 16, 10, 0, 0, 0),
        ('tiny', 'yuv420p', 2, 2, 8, 0, 1, 1), ('wide', 'yuv420p', 512, 16, 8, 0, 1, 1)]:
    f = '/tmp/_mk_%s.avif' % name
    subprocess.check_call(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'testsrc2=size=%dx%d' % (w, h), '-frames:v', '1', '-c:v', 'libaom-av1', '-still-picture', '1',
                           '-cpu-used', '8', '-pix_fmt', pix, f])
    blob = open(f, 'rb').read()
    pr = subprocess.check_output(['ffprobe', '-v', 'error', '-show_entries', 'stream=width,height', '-of', 'csv=p=0', f]).decode().strip().split(',')
    emit('ff_' + name, blob, dw=int(pr[0]), dh=int(pr[1]), depth=depth, mono=mono, sx=sx, sy=sy, rot=0, mirror=0, alpha=0, grid=0)
# assembled files: every container feature
seq, data = payload('yuv420p', 80, 60)
base = dict(depth=8, mono=0, sx=1, sy=1, alpha=0, grid=0, mirror=0, rot=0)
def ex(**k): d = dict(base); d.update(k); return d
irot = lambda a: box(b'irot', bytes([a]))
imir = lambda a: box(b'imir', bytes([a]))
clap = lambda wn, wd, hn, hd, xn, xd, yn, yd: box(b'clap', struct.pack('>IIIIiIiI', wn, wd, hn, hd, xn, xd, yn, yd))
emit('b_plain', build(seq, data, 80, 60), dw=80, dh=60, **ex())
emit('b_irot1', build(seq, data, 80, 60, [irot(1)]), dw=60, dh=80, **ex(rot=1))
emit('b_irot2', build(seq, data, 80, 60, [irot(2)]), dw=80, dh=60, **ex(rot=2))
emit('b_irot3', build(seq, data, 80, 60, [irot(3)]), dw=60, dh=80, **ex(rot=3))
emit('b_imir0', build(seq, data, 80, 60, [imir(0)]), dw=80, dh=60, **ex(mirror=1))
emit('b_imir1', build(seq, data, 80, 60, [imir(1)]), dw=80, dh=60, **ex(mirror=2))
emit('b_clap', build(seq, data, 80, 60, [clap(40, 1, 30, 1, 0, 1, 0, 1)]), dw=40, dh=30, **ex())
emit('b_clap_irot', build(seq, data, 80, 60, [clap(40, 1, 30, 1, 0, 1, 0, 1), irot(1)]), dw=30, dh=40, **ex(rot=1))
emit('b_clap_bad', build(seq, data, 80, 60, [clap(100, 1, 30, 1, 0, 1, 0, 1)]), dw=80, dh=60, **ex())   # larger than the image: ignored
emit('b_alpha', build(seq, data, 80, 60, alpha=True), dw=80, dh=60, **ex(alpha=1))
emit('b_grid', build(seq, data, 80, 60, grid=(2, 3, 240, 120)), dw=240, dh=120, **ex(grid=1))
emit('b_iloc0', build(seq, data, 80, 60, iloc_ver=0), dw=80, dh=60, **ex())
emit('b_iloc2', build(seq, data, 80, 60, iloc_ver=2), dw=80, dh=60, **ex())
emit('b_idat', build(seq, data, 80, 60, use_idat=True), dw=80, dh=60, **ex())
emit('b_bigbox', build(seq, data, 80, 60, big_mdat=True), dw=80, dh=60, **ex())
emit('b_openbox', build(seq, data, 80, 60, open_mdat=True), dw=80, dh=60, **ex())
emit('b_noav1c', build(seq, data, 80, 60, no_av1c=True), dw=80, dh=60, **ex())
with open(os.path.join(D, 'manifest.txt'), 'w') as f:
    for name, e in manifest:
        f.write('%s dw=%d dh=%d depth=%d mono=%d sx=%d sy=%d rot=%d mirror=%d alpha=%d grid=%d\n' % (name, e['dw'], e['dh'], e['depth'], e['mono'], e['sx'], e['sy'], e['rot'], e['mirror'], e['alpha'], e['grid']))
print(len(manifest), 'samples')
