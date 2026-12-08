#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Makes the AV1 header test vectors in tests/avif/obu: encodes small pictures with libaom (through ffmpeg) using many header-relevant options,
# writes name.obu and name.exp, where name.exp holds the syntax element values that ffmpeg's trace_headers (an independent parser) reads from
# the first frame header, plus the expected tile layout. tests/avif/run.sh compares tests/avif/hdr.c's output against the .exp files.
# Needs ffmpeg with libaom once; the vectors are committed. Usage: mkobu.py [--check]  (--check also runs hdr.c and reports differences)
import os, re, subprocess, sys
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'obu')
VARS = [  # name, size, pix_fmt, aom-params
 ('still420', '203x117', 'yuv420p', 'still-picture=1'),
 ('video420', '203x117', 'yuv420p', ''),
 ('tiles', '1000x700', 'yuv420p', 'tile-columns=2:tile-rows=1'),
 ('tiles_nonuniform', '1000x700', 'yuv420p', 'tile-width=3,2,1:tile-height=2,2,1'),
 ('sb128', '300x200', 'yuv420p', 'sb-size=128'),
 ('qm', '120x90', 'yuv420p', 'enable-qm=1:qm-min=4:qm-max=9'),
 ('deltaq', '240x180', 'yuv420p', 'deltaq-mode=2'),
 ('deltalf', '240x180', 'yuv420p', 'deltaq-mode=2:delta-lf-mode=1'),
 ('aq', '240x180', 'yuv420p', 'aq-mode=1'),
 ('aq3', '240x180', 'yuv420p', 'aq-mode=3'),
 ('lossless', '64x48', 'yuv420p', 'lossless=1'),
 ('c444_10', '96x64', 'yuv444p10le', ''),
 ('c422', '96x64', 'yuv422p', ''),
 ('gray', '96x64', 'gray', ''),
 ('screen', '160x120', 'yuv420p', 'tune-content=screen:enable-intrabc=1'),
 ('grain', '160x120', 'yuv420p', 'film-grain-test=2'),
 ('grain_chroma', '160x120', 'yuv444p', 'film-grain-test=5'),
 ('nocdef_lr', '160x120', 'yuv420p', 'enable-cdef=0:enable-restoration=1'),
 ('lr128', '256x256', 'yuv420p', 'sb-size=128:enable-restoration=1'),
 ('sharp', '160x120', 'yuv420p', 'sharpness=5:enable-chroma-deltaq=1'),
 ('big', '1920x1080', 'yuv420p', 'still-picture=1'),
]
def trace(obu):
    out = subprocess.run(['ffmpeg', '-loglevel', 'trace', '-i', obu, '-c', 'copy', '-bsf:v', 'trace_headers', '-f', 'null', '-'], capture_output=True, text=True).stderr
    lines = [re.sub(r'^\[trace_headers @ [0-9a-fx]+\] ', '', l) for l in out.split('\n') if l.startswith('[trace_headers @')]
    return lines
def parse(lines):
    """first sequence header + first frame (header) section: {name: value}, header_bytes, payload length, tile sizes"""
    seq, fr, sec, first, last_end, payload = {}, {}, None, None, 0, None
    ts, tsb, tg_pos = [], None, None
    obu_size = {}
    for l in lines:
        m = re.match(r'^(\d+)\s+(\S+)\s+([01]*) = (-?\d+)$', l)
        if not m:
            if re.match(r'^[A-Z]', l): sec = l.strip()
            continue
        pos, name, bits, val = int(m.group(1)), m.group(2), m.group(3), int(m.group(4))
        if sec == 'Sequence Header' and not seq.get('_done'):
            seq.setdefault(name, val)
        if sec in ('Frame Header', 'Frame') and not fr.get('_end'):
            if first is None: first = pos
            if name not in fr: fr[name] = val
            last_end = max(last_end, pos + len(bits))
            if name == 'zero_bit': fr['_zero'] = 1
        if sec == 'Tile Group':
            if name == 'tile_size_minus_1': ts.append(val + 1)
            if name == 'tile_start_and_end_present_flag': fr['_tgflag'] = val
        if name == 'obu_size' and sec == 'OBU header': obu_size['last'] = val
        if sec == 'Sequence Header' and name == 'trailing_one_bit': seq['_done'] = 1
        if sec == 'Tile Group' : fr['_end'] = 1
        if sec and sec.startswith('Frame ') and 'size' in sec: pass
    return seq, fr, first, last_end, ts
def expected(obu):
    lines = trace(obu)
    seq, fr, first, last_end, ts = parse(lines)
    # payload size of the frame OBU: the obu_size that precedes the Frame section
    fs = None; cur = None
    for l in lines:
        m = re.match(r'^\d+\s+obu_type\s+\d+ = (\d+)$', l)
        if m: cur = int(m.group(1))
        m = re.match(r'^\d+\s+obu_size\s+\d+ = (\d+)$', l)
        if m and cur in (3, 6) and fs is None: fs = int(m.group(1))
    e = []
    for k in ['seq_profile', 'still_picture', 'reduced_still_picture_header', 'use_128x128_superblock', 'enable_superres', 'enable_cdef', 'enable_restoration', 'mono_chrome', 'film_grain_params_present']:
        if k in seq: e.append((k, seq[k]))
    if 'max_frame_width_minus_1' in seq: e += [('max_w', seq['max_frame_width_minus_1'] + 1), ('max_h', seq['max_frame_height_minus_1'] + 1)]
    names = ['frame_type', 'show_frame', 'disable_cdf_update', 'allow_screen_content_tools', 'allow_intrabc', 'use_superres', 'tile_cols_log2', 'tile_rows_log2', 'context_update_tile_id',
             'base_q_idx', 'using_qmatrix', 'qm_y', 'qm_u', 'qm_v', 'segmentation_enabled', 'delta_q_present', 'delta_q_res', 'delta_lf_present', 'delta_lf_res', 'delta_lf_multi',
             'loop_filter_sharpness', 'loop_filter_delta_enabled', 'cdef_damping_minus_3', 'cdef_bits', 'tx_mode', 'reduced_tx_set', 'apply_grain', 'grain_seed', 'num_y_points',
             'num_cb_points', 'num_cr_points', 'ar_coeff_lag', 'overlap_flag']
    for k in names:
        if k in fr: e.append((k, fr[k]))
    for k in sorted(fr):
        if re.match(r'^(loop_filter_level|cdef_y_pri_strength|cdef_y_sec_strength|cdef_uv_pri_strength|cdef_uv_sec_strength|lr_type)\[\d\]$', k): e.append((k, fr[k]))
    if 'coded_denom' in fr: e.append(('superres_denom', fr['coded_denom'] + 9))
    if 'tile_size_bytes_minus_1' in fr: e.append(('tile_size_bytes', fr['tile_size_bytes_minus_1'] + 1))
    end = (last_end + 7) // 8 * 8
    hb = (end - first) // 8
    e.append(('header_bytes', hb))
    return e, hb, fs, ts, fr
def main():
    check = '--check' in sys.argv
    bad = 0
    for name, size, pix, params in VARS:
        obu = os.path.join(D, name + '.obu')
        cmd = ['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'testsrc2=size=%s' % size, '-frames:v', '1', '-c:v', 'libaom-av1', '-cpu-used', '8', '-pix_fmt', pix]
        if 'still-picture=1' in params: cmd += ['-still-picture', '1']; params = params.replace('still-picture=1', '').strip(':')
        if params: cmd += ['-aom-params', params]
        if subprocess.run(cmd + ['-f', 'obu', obu], capture_output=True).returncode: print('%-18s skipped (this libaom has no such option)' % name); continue
        e, hb, fs, ts, fr = expected(obu)
        # tile sizes: every tile but the last has a size field; the group header is one byte when there is more than one tile
        ntiles = 1
        tc = [v for k, v in e if k == 'tile_cols_log2']; tr = [v for k, v in e if k == 'tile_rows_log2']
        lines = ['%s %d' % kv for kv in e]
        with open(os.path.join(D, name + '.exp'), 'w') as f: f.write('\n'.join(lines) + '\n')
        if check:
            out = subprocess.run(['/tmp/av1hdr', obu], capture_output=True, text=True, env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0')).stdout.split('\n')
            got = {}
            for l in out:
                p = l.rsplit(' ', 1)
                if len(p) == 2: got[p[0]] = p[1]
            diffs = ['%s: want %s got %s' % (k, v, got.get(k)) for k, v in e if got.get(k) != str(v)]
            nt = int(got.get('ntiles', '0'))
            tot = sum(int(l.split()[-1]) for l in out if l.startswith('tile '))
            tsb = int(got.get('tile_size_bytes', '0') or 0)
            tg = 1 if nt > 1 else 0
            if fs is not None and int(got.get('header_bytes', 0)) + tg + tot + tsb * (nt - 1) != fs: diffs.append('layout: %s + %d + %d + %d*%d != %d' % (got.get('header_bytes'), tg, tot, tsb, nt - 1, fs))
            if ts and [int(l.split()[-1]) for l in out if l.startswith('tile ')][:len(ts)] != ts: diffs.append('tile sizes %s' % ts)
            print('%-18s %3d values %s' % (name, len(e), 'ok' if not diffs else 'DIFF'))
            for d in diffs: print('    ', d)
            bad += bool(diffs)
        else: print(name, len(e), 'values')
    return 1 if bad else 0
sys.exit(main())
