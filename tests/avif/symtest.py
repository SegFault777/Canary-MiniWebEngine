#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Symbol decoder round trip: a range *encoder* derived from the decoder's definition in the AV1 specification (section 8.2.6: the interval
# of symbol s is [cur_s, prev_s) counted down from the top, bits are the binary expansion of the code value, followed by a trailing 1 and
# zero padding) writes random symbols, booleans and literals with random and adapting CDFs; tests/avif/sym.c decodes them with av1_sym_*.
# Usage: symtest.py DIR [cases]  writes DIR/caseN.txt and DIR/caseN.bin
import os, random, sys
def fl2(x): return x.bit_length() - 1
class Enc:
    def __init__(self, noupd): self.L = 0; self.R = 1 << 15; self.nbits = 15; self.noupd = noupd
    def sym(self, cdf, N, s):
        cur_list = []
        cur = self.R
        prev = cur
        for k in range(s + 1):
            prev = cur
            f = (1 << 15) - cdf[k]
            cur = (((self.R >> 8) * (f >> 6)) >> 1) + 4 * (N - k - 1)
        self.L += self.R - prev
        self.R = prev - cur
        b = 15 - fl2(self.R)
        self.L <<= b; self.R <<= b; self.nbits += b
        if not self.noupd:
            rate = 3 + (cdf[N] > 15) + (cdf[N] > 31) + min(fl2(N), 2)
            tmp = 0
            for i in range(N - 1):
                if i == s: tmp = 1 << 15
                if tmp < cdf[i]: cdf[i] -= (cdf[i] - tmp) >> rate
                else: cdf[i] += (tmp - cdf[i]) >> rate
            cdf[N] += cdf[N] < 32
    def bool(self, v): self.sym([1 << 14, 1 << 15, 0], 2, v)   # no update in read_bool: the cdf is rebuilt each time
    def finish(self):
        # any code value in [L, L + R) decodes the same symbols; R >= 2^15 in the units of the last bit. Choose the value with the most trailing
        # zeros that still carries the trailing one bit (the decoder reads that bit as data too): round L up to a multiple of 2^14 and set
        # bit 14, so the value is below L + 2^15. The stream is that value without its 14 low zero bits, then zero padding to a byte.
        e = ((self.L + (1 << 14) - 1) & ~((1 << 14) - 1)) | (1 << 14)
        assert e < self.L + self.R
        nb = self.nbits - 14
        v = e >> 14
        assert v < (1 << nb)
        pad = (-nb) % 8
        v <<= pad; nb += pad
        return v.to_bytes(nb // 8, 'big')
def rand_cdf(rnd, N):
    pts = sorted(rnd.randint(1, 32767) for _ in range(N - 1))
    if rnd.random() < 0.3: pts = [min(32767, int(32768 * (1 - 0.5 ** (i + 1)))) for i in range(N - 1)]   # skewed
    return pts + [32768, rnd.choice([0, 0, 5, 20, 31, 32])]
def main():
    d = sys.argv[1]; cases = int(sys.argv[2]) if len(sys.argv) > 2 else 60
    os.makedirs(d, exist_ok=True)
    for c in range(cases):
        rnd = random.Random(1000 + c)
        noupd = c % 3 == 2
        enc = Enc(noupd)
        nctx = rnd.randint(1, 12)
        Ns = [rnd.choice([2, 2, 3, 4, 5, 6, 8, 9, 13, 16]) for _ in range(nctx)]
        init = [rand_cdf(rnd, N) for N in Ns]
        work = [list(x) for x in init]
        lines = ['noupdate %d' % noupd] + ['C %d %d %s' % (i, Ns[i], ' '.join(map(str, init[i]))) for i in range(nctx)]
        nops = rnd.choice([1, 2, 5, 40, 300, 2000, 6000]) if c > 3 else c + 1
        for _ in range(nops):
            r = rnd.random()
            if r < 0.7:
                i = rnd.randrange(nctx)
                # sample from the current cdf (so adaptation sees realistic data) most of the time, uniformly otherwise
                if rnd.random() < 0.8:
                    u = rnd.randrange(32768); s = next(k for k in range(Ns[i]) if u < work[i][k])
                else: s = rnd.randrange(Ns[i])
                enc.sym(work[i], Ns[i], s); lines.append('S %d %d' % (i, s))
            elif r < 0.85:
                v = rnd.randrange(2); enc.bool(v); lines.append('B %d' % v)
            else:
                nb = rnd.randint(1, 12); v = rnd.randrange(1 << nb)
                for k in range(nb - 1, -1, -1): enc.bool((v >> k) & 1)
                lines.append('L %d %d' % (nb, v))
        open(os.path.join(d, 'case%d.txt' % c), 'w').write('\n'.join(lines) + '\n')
        open(os.path.join(d, 'case%d.bin' % c), 'wb').write(enc.finish())
    print(cases, 'cases')
main()
