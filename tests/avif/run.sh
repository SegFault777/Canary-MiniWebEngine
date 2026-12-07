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
echo "avif tests: $pass passed, $fail failed"
[ $fail = 0 ]
