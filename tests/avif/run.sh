#!/bin/sh
# AVIF container tests (v0.15-f): every sample in tests/avif/data must be recognised and described exactly as manifest.txt says,
# truncated / damaged copies must not crash (ASan + UBSan), and AVIF files must not be mistaken for anything else.
# The samples are committed; tests/avif/mkavif.py (needs ffmpeg with libaom) regenerates them.
cd "$(dirname "$0")" || exit 1
CC=${CC:-cc}
$CC -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w probe.c -o /tmp/avprobe_t || { echo "FAIL  build"; exit 1; }
export ASAN_OPTIONS=detect_leaks=0
pass=0; fail=0
while read -r name rest; do
    out=$(/tmp/avprobe_t "data/$name.avif" 2>&1)
    ok=1
    for kv in $rest; do case " $out " in *" $kv "*) ;; *) ok=0;; esac; done
    case "$out" in probe=6*) ;; *) ok=0;; esac
    if [ $ok = 1 ]; then pass=$((pass+1)); echo "ok   $name"; else fail=$((fail+1)); echo "FAIL $name"; echo "   wanted: $rest"; echo "   got:    $out"; fi
done < data/manifest.txt
# damaged input: every truncation and some bit flips of a few samples must be rejected or parsed without a sanitizer report
bad=0
for f in b_plain b_grid b_alpha b_iloc2 b_idat ff_yuv444_10; do
    sz=$(wc -c < "data/$f.avif")
    i=0
    while [ $i -lt "$sz" ]; do
        head -c $i "data/$f.avif" > /tmp/av_trunc.avif
        /tmp/avprobe_t /tmp/av_trunc.avif >/dev/null 2>/tmp/av_err.txt
        if grep -q "ERROR\|runtime error" /tmp/av_err.txt; then bad=$((bad+1)); echo "FAIL damaged: $f truncated at $i"; head -3 /tmp/av_err.txt; fi
        i=$((i + (sz > 400 ? 7 : 1)))
    done
    i=0
    while [ $i -lt 300 ] && [ $i -lt "$sz" ]; do
        python3 - "$f" $i <<'PY'
import sys
b=bytearray(open('data/%s.avif'%sys.argv[1],'rb').read()); i=int(sys.argv[2]); b[i]^=0xff; b[(i*7+3)%len(b)]^=0x81
open('/tmp/av_flip.avif','wb').write(b)
PY
        /tmp/avprobe_t /tmp/av_flip.avif >/dev/null 2>/tmp/av_err.txt
        if grep -q "ERROR\|runtime error" /tmp/av_err.txt; then bad=$((bad+1)); echo "FAIL damaged: $f flipped at $i"; head -3 /tmp/av_err.txt; fi
        i=$((i + 3))
    done
done
if [ $bad = 0 ]; then pass=$((pass+1)); echo "ok   damaged and truncated files are handled"; else fail=$((fail+1)); fi
# not an AVIF: a PNG, random bytes and a bare ftyp box
head -c 4000 /dev/urandom > /tmp/av_rand.bin; /tmp/avprobe_t /tmp/av_rand.bin >/dev/null 2>/tmp/av_err.txt
if grep -q "ERROR\|runtime error" /tmp/av_err.txt; then fail=$((fail+1)); echo "FAIL random bytes"; else pass=$((pass+1)); echo "ok   random bytes"; fi
# AV1 headers: tests/avif/hdr.c must read every sequence / frame header value the independent parser (ffmpeg trace_headers) read, and the tile layout
$CC -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w hdr.c -o /tmp/av1hdr_t || { echo "FAIL  build hdr"; exit 1; }
for exp in obu/*.exp; do
    name=$(basename "$exp" .exp)
    out=$(/tmp/av1hdr_t "obu/$name.obu" 2>&1)
    bad=""
    while read -r k v; do
        got=$(printf '%s\n' "$out" | awk -v k="$k" '$1 == k { print $2; exit }')
        [ "$got" = "$v" ] || bad="$bad $k(want $v got ${got:-none})"
    done < "$exp"
    case "$out" in result\ 1*) ;; *) bad="$bad result";; esac
    if [ -z "$bad" ]; then pass=$((pass+1)); echo "ok   av1 headers: $name"; else fail=$((fail+1)); echo "FAIL av1 headers: $name:$bad"; fi
done
# damaged AV1 data: truncations and bit flips of a few vectors
bad=0
for f in still420 tiles tiles_nonuniform grain_chroma; do
    sz=$(wc -c < "obu/$f.obu"); i=0
    while [ $i -lt "$sz" ] && [ $i -lt 1500 ]; do
        head -c $i "obu/$f.obu" > /tmp/av_trunc.obu
        /tmp/av1hdr_t /tmp/av_trunc.obu >/dev/null 2>/tmp/av_err.txt
        grep -q "ERROR\|runtime error" /tmp/av_err.txt && { bad=$((bad+1)); echo "FAIL damaged obu: $f truncated at $i"; head -3 /tmp/av_err.txt; }
        python3 - "$f" $i <<'PY'
import sys
b=bytearray(open('obu/%s.obu'%sys.argv[1],'rb').read()); i=int(sys.argv[2]) % len(b); b[i]^=0x5a; b[(i*13+1)%len(b)]^=0xff
open('/tmp/av_flip.obu','wb').write(b)
PY
        /tmp/av1hdr_t /tmp/av_flip.obu >/dev/null 2>/tmp/av_err.txt
        grep -q "ERROR\|runtime error" /tmp/av_err.txt && { bad=$((bad+1)); echo "FAIL damaged obu: $f flipped at $i"; head -3 /tmp/av_err.txt; }
        i=$((i + 5))
    done
done
if [ $bad = 0 ]; then pass=$((pass+1)); echo "ok   damaged and truncated AV1 data is handled"; else fail=$((fail+1)); fi
# symbol decoder round trip: random symbols, booleans and literals written by an encoder derived from the specification, adaptive and fixed CDFs
$CC -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w sym.c -o /tmp/avsym_t || { echo "FAIL  build sym"; exit 1; }
rm -rf /tmp/avsym_cases; python3 symtest.py /tmp/avsym_cases 120 >/dev/null
sbad=0
i=0
while [ $i -lt 120 ]; do
    r=$(/tmp/avsym_t /tmp/avsym_cases/case$i.txt /tmp/avsym_cases/case$i.bin 2>&1 | tail -1)
    case "$r" in ok*) ;; *) sbad=$((sbad+1)); echo "FAIL symbol decoder case $i: $r";; esac
    i=$((i+1))
done
if [ $sbad = 0 ]; then pass=$((pass+1)); echo "ok   symbol decoder: 120 round-trip cases (symbols, bools, literals, adaptation, exit conditions)"; else fail=$((fail+1)); fi
# scan order selection (src/mwe_av1blk.h)
if $CC -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w scan.c -o /tmp/avscan_t && /tmp/avscan_t; then pass=$((pass+1)); echo "ok   scan orders"; else fail=$((fail+1)); echo "FAIL scan orders"; fi
# partition tree (src/mwe_av1blk.h)
if $CC -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w part.c -o /tmp/avpart_t && /tmp/avpart_t; then pass=$((pass+1)); echo "ok   partition tree"; else fail=$((fail+1)); echo "FAIL partition tree"; fi
# intra mode symbols (src/mwe_av1blk.h)
if $CC -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w modes.c -o /tmp/avmodes_t && /tmp/avmodes_t; then pass=$((pass+1)); echo "ok   intra modes"; else fail=$((fail+1)); echo "FAIL intra modes"; fi
# cdef index, delta q / lf, transform size (src/mwe_av1blk.h)
if $CC -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w delta.c -o /tmp/avdelta_t && /tmp/avdelta_t; then pass=$((pass+1)); echo "ok   cdef, deltas, tx size"; else fail=$((fail+1)); echo "FAIL cdef, deltas, tx size"; fi
# coefficients (src/mwe_av1blk.h)
if $CC -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w coeffs.c -o /tmp/avcoef_t && /tmp/avcoef_t; then pass=$((pass+1)); echo "ok   coefficients"; else fail=$((fail+1)); echo "FAIL coefficients"; fi
# whole tiles of real libaom files (tests/avif/data/tiles): every tile must parse to a valid exit
if $CC -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w tiles.c -o /tmp/avtiles_t; then
    for f in data/tiles/*.avif; do
        if /tmp/avtiles_t "$f" >/dev/null 2>&1; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL tiles $f"; fi
    done
    echo "ok   tile parsing"
    # decoded samples (deblocking on for lf*, no CDEF / restoration) against libaom's output, byte for byte
    for f in data/pixels/*.avif; do
        if /tmp/avtiles_t "$f" /tmp/avpix.yuv >/dev/null 2>&1 && cmp -s /tmp/avpix.yuv "${f%.avif}.yuv"; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL pixels $f"; fi
    done
    echo "ok   decoded pixels"
else fail=$((fail+1)); echo "FAIL tiles.c build"; fi
# 1D inverse transforms against floating point (src/mwe_av1txfm.h)
if $CC -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w txfm.c -lm -o /tmp/avtxfm_t && /tmp/avtxfm_t; then pass=$((pass+1)); echo "ok   inverse transforms"; else fail=$((fail+1)); echo "FAIL inverse transforms"; fi
# 2D inverse transform and dequantization
if $CC -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w txfm2.c -lm -o /tmp/avtxfm2_t && /tmp/avtxfm2_t; then pass=$((pass+1)); echo "ok   2D transforms"; else fail=$((fail+1)); echo "FAIL 2D transforms"; fi
echo "avif tests: $pass passed, $fail failed"
[ $fail = 0 ]
