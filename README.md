<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logo/MWEWORD.png">
    <img src="docs/logo/MWEWORD_B.png" alt="MiniWebEngine" width="420">
  </picture>
</p>

<p align="center"><b>A Browser Engine, Simplified.</b></p>

[![Build](../../actions/workflows/Build.yml/badge.svg)](../../actions/workflows/Build.yml)
[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)

A small, zero-dependency HTML5 + CSS3 rendering engine written in C99.

**Current version: v0.15-t** - large HTML5 / CSS3 subset (flexbox, grid, tables, floats, `@media`,
`var()`, `calc()`, gradients, rounded corners, shadows) **plus a JavaScript subset**: an ECMAScript
interpreter with a garbage-collected heap, regular expressions, and DOM bindings (queries, mutation,
events, timers).

MiniWebEngine parses HTML and CSS, runs the cascade, lays the page out, rasterizes it with an
embedded anti-aliased vector font, and either streams a BMP (CLI) or paints into your own pixel
buffer (library). It is built around one goal: stay small and dependency-free.

- **No external dependencies.** The engine source calls no libc function; only the optional CLI uses
  `fopen`/`fread`/`fwrite`/`fclose`. No `malloc` (static arena and a static JS heap), no `libm`.
  (Compilers may still emit `memcpy`/`memmove`/`memset`/`strlen` for struct copies and loops.)
- About 2.7 MB stripped on Linux (`-Os`), 0.4 MB with `-DMWE_NO_CJK`: the CJK font outlines are about 2.4 MB, the Latin/Greek/Cyrillic outlines about 95 KB and the JavaScript engine about 130 KB (about 3.2 MB in total with the CJK glyphs). Static memory is large (about 70 MB of zero-initialized `.bss`: 16 MB
  document arena + 24 MB JS heap + buffers) but pages are only touched when used
- Library API in `mwe.h`; the same code backs the CLI and [MiniBrowser](browser/README.md)
- Streaming CLI output: the page is rendered in 32-row bands, no full-size framebuffer
- Fuzzed with ASan/UBSan (several thousand mutated pages and scripts, also with a GC-stress build)

> **Naming note:** MiniWebEngine and MiniBrowser are separate from **MiniWeb**, the browser
> built into the MiniWin operating system.

## Build

```sh
# CLI (Linux / MinGW)
cc -std=c99 -Os -s -ffunction-sections -fdata-sections -Wl,--gc-sections mwe.c -o mwe
# macOS
cc -std=c99 -Os -ffunction-sections -fdata-sections -Wl,-dead_strip mwe.c -o mwe && strip mwe
# Library object (see mwe.h)
cc -std=c99 -Os -DMWE_LIB -c mwe.c
```

```sh
./mwe input.html output.bmp [width]      # width 64-2048, default 800
./mwe test2.html out.bmp 960             # the dev2 feature page
```

![dev2 feature page rendered by MiniWebEngine](docs/test2.png)

## Fonts

v0.6 uses the **Noto Sans** family only: every glyph (Latin, Greek, Cyrillic, Simplified Chinese, Hangul;
Regular + Bold) is an outline of **Noto Sans CJK** (SC and KR faces), embedded in `src/mwe_font.h`. CJK text wraps
between characters with basic kinsoku rules (closing punctuation never starts a line). The font is
under the SIL Open Font License 1.1 - see [NOTICE.md](NOTICE.md) and [fonts/README.md](fonts/README.md).
`mwe --licenses` / `mwe_licenses()` print the notice. Build with `-DMWE_NO_CJK` for a small
Latin-only binary (about 0.3 MB; about 3.2 MB with Chinese and Korean).

![CJK test page](docs/cjk.png)

## v0.15 (work in progress)

- **Real `ArrayBuffer`, typed arrays and `DataView`** (`src/mwe_js_typed.h`): Int8/Uint8/Uint8Clamped/Int16/Uint16/Int32/Uint32/Float32/Float64 are views on shared bytes with the specified conversions; `Response`, `Blob`, `fetch()` bodies, `XMLHttpRequest` (`arraybuffer`, `blob`) and `TextEncoder`/`TextDecoder` carry raw bytes. Buffers are limited to a quarter of the JavaScript heap. No `BigInt64Array`.
- **ES modules** (`src/mwe_js_module.h`, the loader in `src/mwe_js_prelude.js`): `<script type="module">` (inline and `src`), `import` / `export` in all forms (named, default, `* as`, re-exports, `export *`, `export * as ns`, destructured exports), live bindings, cyclic imports (function declarations exist from link time), top-level `await`, dynamic `import()` (also from classic scripts, with `{ with: { type: 'json' } }`), `import.meta.url`, JSON modules, `<script type="importmap">` (imports, prefix keys, scopes), a module cache keyed by URL, namespace objects with sorted keys. `tests/net/mods/` runs the same files in Node: the output is identical byte for byte. Limits: modules run after the classic scripts and `DOMContentLoaded` does not wait for them; module code is not strict; no `import defer`/source phase imports, no `export` of `await`-pending cycles with full spec ordering (a module in a cycle is skipped, not awaited); the module MIME type is not checked.
- **`localStorage` / `sessionStorage` (Web Storage)** (prelude section "Web Storage", natives `__storeLoad` / `__storeSave` in `src/mwe_js_web.h`, host side `browser/mb_store.inc`): `Storage` is a `Proxy` with `length`, `key(n)`, `getItem` / `setItem` / `removeItem` / `clear`, property access (`localStorage.a = 1`, `in`, `delete`, `Object.keys`), string coercion of keys and values, `instanceof Storage` and a quota of 1.5 MiB (UTF-8 bytes of keys and values; the host stores at most 4 MiB of JSON per origin) that throws `QuotaExceededError`. The data is kept per origin; the host persists it through `mwe_js_set_storage()` (a lazy 50 ms flush after a change, plus `mwe_js_flush_storage()` before every navigation). MiniBrowser writes one file per origin (`mb_plat_store_read/write`: `$MB_STORE_DIR` in the headless host, `%LOCALAPPDATA%\\MiniBrowser\\storage` on Windows - the Windows code is only compiled by CI, never run) and keeps `sessionStorage` in memory (8 origins) so it survives navigations but not a restart. Opaque origins (`file:`, `about:`, `data:`) and hosts without the hooks keep the data in memory only. Not done: the `storage` event, per-tab session storage, stores larger than the quota. `instanceof` now looks through a `Proxy` to its target's prototype. Tests: `tests/net/run.sh` (7 cases).
- **IndexedDB, a subset** (prelude section "IndexedDB"): `indexedDB.open` (with `upgradeneeded`, `VersionError`), `deleteDatabase`, `databases()`, `IDBDatabase` (`createObjectStore` with `keyPath` / `autoIncrement`, `deleteObjectStore`, `transaction`, `close`), `IDBTransaction` (`readonly` / `readwrite` / `versionchange`, `complete` / `abort` / `error`, `abort()` rolls every write back), `IDBObjectStore` (`add`, `put`, `get`, `getAll`, `getKey`, `getAllKeys`, `count`, `delete`, `clear`, `openCursor`, `openKeyCursor`, `createIndex`, `index`, `deleteIndex`), `IDBIndex` (unique, multiEntry, key paths incl. arrays), `IDBKeyRange`, cursors (`continue`, `advance`, `update`, `delete`, `next`/`prev`/`unique` directions) and `ConstraintError` / `DataError` / `NotFoundError` / `ReadOnlyError` / `TransactionInactiveError` / `QuotaExceededError`. Requests run one per timer tick and fire `success` / `error` as events (handlers, `addEventListener`, `preventDefault()` on an error keeps the transaction alive). All databases of an origin are one JSON document that the host stores through the same hook as `localStorage` (kind 2: `<hash>.idb` next to the `.json` files, at most about 3.9 MB, a commit that would exceed it is rolled back with `QuotaExceededError`). Not done: values are copied through JSON (no `Date`, `Map`, `Set`, typed arrays, `undefined` or cycles inside values), `Date` and binary keys, `IDBKeyRange` on compound keys beyond ordering, `getAll` with options objects, blocked / `versionchange` events between connections, `IDBCursorWithValue` / `IDBFactory` classes as constructors, durability options; lookups are linear scans, so it is meant for small data. Tests: `tests/net/run.sh` (14 cases, pages in `tests/net/idb/`).
- **CORS and credentials for `fetch` / XHR** (prelude section "CORS", host side `xh_has()` in `browser/mb_net.inc`): a request to another origin (scheme + host + port; `file:` to `file:` counts as same-origin) follows the browser rules. The `Origin` header is sent; a request that is not simple (method other than GET/HEAD/POST, a header outside `Accept` / `Accept-Language` / `Content-Language` / `Content-Type`, or a Content-Type other than form / multipart / text) first gets an `OPTIONS` preflight with `Access-Control-Request-Method` / `-Headers`, checked against `Access-Control-Allow-Methods` / `-Headers` (wildcards only without credentials, never for `Authorization`) and cached for `Access-Control-Max-Age` (default 5 s, at most 600 s); the response must carry a matching `Access-Control-Allow-Origin` (`*` only without credentials) and, with credentials, `Access-Control-Allow-Credentials: true`, otherwise `fetch` rejects with a `TypeError` and XHR fires `error`. Only CORS-safelisted and `Access-Control-Expose-Headers` response headers are visible, `Response.type` is `cors` / `opaque`, `mode: 'no-cors'` (simple requests only) gives an opaque response and `mode: 'same-origin'` refuses cross-origin URLs. `credentials` (`omit`, `same-origin` default, `include`) and `XMLHttpRequest.withCredentials` decide about cookies: when none are allowed the host sends no `Cookie` header and ignores `Set-Cookie` (the script layer passes a private `x-mwe-nocookie` header, `x-mwe-*` headers never go on the wire). The existing SameSite / third-party cookie rules still apply on top. Also new: `location.hostname` (without the port) and `location.port`. Not done: redirects are followed by the host and only the final response is checked, no `Access-Control-Allow-Private-Network`, no `Vary: Origin` caching rules, `Request.mode: 'navigate'`, no `credentials` for `EventSource` / `WebSocket` / `<img crossorigin>`. Tests: `tests/net/run.sh` (29 cases, page `tests/net/cors/cors1.html`, a second server instance on `PORT+1` is the other origin).
- **AVIF, stages 1, 2a and 2b (headers and entropy decoder only: AVIF images are still not drawn)** (`src/mwe_avif.h`, `src/mwe_av1tab.h` generated by `tools/gen_av1tab.py`, tests in `tests/avif/`): the HEIF / ISO-BMFF container is parsed (`ftyp`, `meta` with `pitm`, `iinf`, `iloc` versions 0-2 with file and `idat` data, 64-bit and open-ended boxes, `iref`, `iprp` / `ipco` / `ipma` with `ispe`, `av1C`, `irot`, `imir`, `clap`, `pixi`, `auxC`) and the AV1 sequence header (specification 5.5, including timing / decoder model fields) is decoded, so `mi_probe()` reports the size an AVIF image is shown at (after crop and rotation), and `MAvif` describes bit depth, monochrome, chroma subsampling, still-picture flags, colour description, alpha item and grid layout. `tools/gen_av1tab.py` turns the constant tables of the AV1 specification (193 tables, about 134 thousand values: default CDFs, scans, quantizer lookups and matrices, filter kernels, ...) into `src/mwe_av1tab.h`; it is not compiled in yet (about 480 KB of source, the unused arrays cost nothing in the binary). 25 sample files (`tests/avif/data`, made by `tests/avif/mkavif.py` from libaom encodes and a hand-built container) cover 4:2:0 / 4:2:2 / 4:4:4 / monochrome, 8 and 10 bit, tiny and wide sizes, rotation, mirroring, clean aperture, alpha, grids and the iloc variants; truncated and bit-flipped copies run under ASan/UBSan. **Stage 2a (v0.15-g, done)**: `src/mwe_av1.h` parses the OBU stream, the sequence header and the uncompressed frame header of key and intra-only frames (frame size, superres, render size, tile layout uniform and non-uniform, quantisation incl. matrices, segmentation, delta q / delta lf, loop filter, CDEF, loop restoration, TX mode, film grain parameters, lossless detection) and the tile group (byte range of every tile). It is checked against an independent parser: `tests/avif/mkobu.py` encodes 21 vectors with libaom (tiles, 128x128 superblocks, quantiser matrices, delta q / lf, adaptive quantisation, lossless, 4:4:4 10 bit, 4:2:2, monochrome, screen content, film grain with chroma, loop restoration, 1920x1080) and records every syntax element ffmpeg's `trace_headers` reads; `tests/avif/hdr.c` must reproduce all of them, the header size and the tile sizes (header + tile groups = OBU size). Not covered by a vector: `allow_intrabc` (libaom did not produce it for the test pictures; the code path is a single flag) and superres (this libaom build has no option for it). Inter frames, `show_existing_frame` and the temporal / spatial layer selection are reported as unsupported. **Stage 2b (v0.15-h, done)**: the symbol decoder of section 8.2 (`init_symbol`, `read_symbol` with CDF adaptation, `read_bool`, `read_literal`, `exit_symbol` with the padding rules) in `src/mwe_av1.h`, and `Av1Cdf`, the set of adaptive CDFs of a tile, generated together with the default tables (`av1_cdf_init(c, qctx)` = `init_non_coeff_cdfs` + `init_coeff_cdfs`). It is tested by a round trip: `tests/avif/symtest.py` contains a range *encoder* derived from the decoder's definition (interval of a symbol counted down from the top, the code value is the binary expansion, the stream ends with a trailing one bit as the exit process expects) and writes random symbols, booleans and literals with random, skewed and adapting CDFs; `tests/avif/sym.c` decodes them with the engine's decoder (120 cases, with and without `disable_cdf_update`, up to 6000 operations each, exit conditions checked). Real streams are the next check: stage 2c parses whole tiles, and a tile only ends with the right padding if every symbol was decoded exactly. **Stage 2c onwards (not started)** is the rest of the AV1 still-picture decoder: block / mode info parsing (5.11), residual and coefficient reading (5.11.39), intra prediction incl. directional, smooth, Paeth, CFL, palette and intra block copy (7.11), inverse transforms (7.13), dequantisation, then loop filter (7.14), CDEF (7.15), loop restoration (7.17), super-resolution (7.16) and film grain (7.18.3), followed by YUV to RGB with the colour description, alpha and grid composition. `-DMWE_NO_AVIF` leaves all AVIF code out. Licence: see NOTICE.md (AOMedia Patent License 1.0).
- **Timer ordering**: microtasks (promise reactions, `queueMicrotask`, `await`) now run after every timer and
  `requestAnimationFrame` callback, not after all due callbacks of a tick (`tests/js/ticks.js`, output equals Node's).
- **AVIF stage 2c, first part**: `tools/gen_av1tab.py` now also reads the syntax and semantics sections (213 tables), and
  `src/mwe_av1blk.h` selects the coefficient scan order and walks the partition tree and reads the intra mode, CDEF, delta, transform size and coefficient symbols, and `av1_decode_tiles()` parses whole tiles
  of intra frames including loop restoration symbols (not segmentation, intrabc or palette blocks). AVIF images are still not drawn.
- **AVIF stage 3, first part**: the inverse transforms and dequantization (`src/mwe_av1txfm.h`), checked against floating point.
- **AVIF stage 3, part 3**: intra prediction (all modes, filter intra, edge filters, chroma-from-luma) is wired into the tile
  decoder. The deblocking filter works too: files encoded without CDEF and restoration decode to exactly libaom's samples. CDEF, restoration
  and the connection to the page renderer are still missing, so pages do not show AVIF images yet.

## What is new in v0.14.1 - CI is green on Linux, macOS and Windows

- **Crash fix**: `aspect-ratio` parsing read an uninitialised token when the value had a single token (`prop()` in `src/mwe_decl.inc`); at `-O2` it crashed (`test6.html`), which is what turned the Linux CI red.
- **Coroutines on Windows x64 are on by default** (mingw / clang): the JavaScript suites, including the ones that only pass with real coroutines, pass on GitHub's `windows-latest` runner. The GC stack scan no longer truncates pointers there. MSVC keeps the fallback.
- **CI** (`.github/workflows/Build.yml`, `tools/ci_run.sh`): macOS Python is used through a virtual environment (system-wide pip is refused there); `timeout` falls back to perl on macOS; the POSIX headless-host network tests are not run on Windows; Windows CRLF in the sticky test; `tests/nolibc.sh` understands macOS symbol names and, off Linux, tolerates the four functions a freestanding program may always need (memcpy, memmove, memset, memcmp) and the Windows stack probe; failing test output is repeated as an annotation.
- **Logo** (`docs/logo/`): icon, and the wordmark for light and dark backgrounds, shown at the top of this README.
- Verified on GitHub's runners: JS suites on x86-64 Linux, Apple silicon and Windows x64 (so the AArch64 and Windows coroutine switches ran on real hardware), image decoders, layout, no-libc, TLS end-to-end, and the network/animation suite (Linux, macOS).

## What is new in v0.14 - animation, 2D transforms, more image formats, coroutines on ARM

- **Lossy WebP (VP8) + ALPH alpha** are decoded (`src/mwe_vp8.h`, tables in `src/mwe_vp8tab.h` generated by `tools/gen_vp8tab.py`): pixel-exact against libwebp on the 8 test images in `tests/img/run.py`, 500 corrupted files under ASan/UBSan without a finding. Animated WebP: first frame.
- **Animated GIF and animated WebP play** (`mi_gif_ex`, `mi_webp_anim`, `mwe_anim_tick`): all frames are kept as full composited canvases (GIF disposal 0-3, local palettes, transparency, interlace; WebP ANMF with libwebp's keyframe rule, blend/dispose methods and non-premultiplied blending, pixel-exact against libwebp on the test files). Delays of 10 ms or less become 100 ms, like browsers; a GIF without a loop extension plays once, with loop count N it plays N+1 times. If all frames do not fit in the page's image budget (16 MB of pixels) or the file is damaged after frame 1, the first frame is shown still. The host calls `mwe_anim_tick(now_ms, viewTop, viewBottom)` from its tick; the MiniBrowser repaints only when a visible image changed frame.
- **Progressive JPEG** (SOF2: spectral selection, successive approximation, restart intervals) is decoded: all coefficients are kept (3 bytes per component sample, bounded by the 24 MB decoder scratch, so very large progressive photos are refused) and the IDCT runs at the end; a file cut off after the first scan shows what arrived. Matches Pillow/libjpeg within +-3 per channel on 8 test files; 600 corrupted files fuzzed under ASan/UBSan.
- **Ctrl+Left/Right** move by word in page text (Ctrl+Shift extends the selection) and in fields; `-` counts as a separator for word moves.
- **requestAnimationFrame** callbacks now receive the frame time (same clock as `performance.now()`); `cancelAnimationFrame` works.
- **CSS animations and transitions** (`src/mwe_anim.inc`): `@keyframes` (from/to/percentages, several properties, implicit start/end for opacity, colors, width, height, transform) with `animation` / `animation-*` (duration, delay incl. negative, iteration count incl. infinite, direction, fill-mode, timing function incl. `cubic-bezier()`), and `transition` / `transition-*` for opacity, color, background-color, transform (translate), width and height (up to two entries). Style is recomputed on every layout, so an animation is an overlay on the cascaded style: the host calls `mwe_anim_tick`, which returns bit 2 while something runs and the host lays out again (about 30 times a second in the MiniBrowser). Colors interpolate premultiplied. Not done: `animation-play-state`, several comma separated animations, `steps()` (treated as linear), `transitionend`/`animationend` events, transitions of other properties, transitions started by `:hover` rules that are the only place declaring `transition`.
- **Fixed: `opacity` was applied twice** to block, float and nested boxes (0.5 painted like 0.25); inline-blocks and inline elements were already right. `tests/layout` checks it.
- **2D matrix transforms** (`src/mwe_xform.inc`): `rotate`, `scale`, `scaleX/Y`, `skew`, `skewX/Y`, `matrix()` and `translate` mixed with them (in CSS order), plus `transform-origin`. An element with such a transform becomes a group of paint commands that is rendered twice offscreen (on white and on black, which recovers colour and alpha of any content) and resampled bilinearly through the inverse matrix: smooth edges, rotated text, borders, shadows and nested transforms work, and `@keyframes`/`animation` can rotate and scale. Clicks, links and JS events hit the transformed shape (inverse mapping). Limits: absolutely positioned descendants are laid out later and do not move with a transformed ancestor; z-index inside a transformed element is flattened; percent translates are added to the final translation (right when `translate` comes first); transitions only cover translate (not rotate/scale); text selection and field caret hit tests ignore transforms; at most 1.5 million offscreen pixels (x2) per group and three nesting levels, beyond that the group is drawn untransformed; 3D transforms and `perspective` are ignored.
- **Coroutines on AArch64** (`mwe_jco_swap` in `src/mwe_js_async.h`: AAPCS64 x19-x28, fp, lr, d8-d15; Linux, BSD, macOS on Apple silicon): `await` really suspends and generators are lazy there too. Tested by running the whole JS suite (including the async/modern/coro suites, which fail in the fallback) on AArch64 under qemu-user, also with GC stress; not run on real ARM hardware or macOS. `sh tests/coro_arch.sh` runs every variant the machine can run; `-DMWE_REQUIRE_COROUTINES` turns a silent fallback into a build error, `-DMWE_NO_COROUTINES` forces it.
- **Coroutines on Windows x64** (mingw / clang GNU inline asm; MSVC is not supported and keeps the fallback): since v0.14.1 on by default. The register save/restore, the initial frame and the Windows calling convention are tested on Linux (`-DMWE_JCO_WIN64_ON_LINUX`), and the whole JavaScript suite (including the async/modern/coro suites) passes on GitHub's `windows-latest` runner with the TEB stack fields (StackBase/StackLimit/DeallocationStack, swapped like fibers do) in place. Not exercised: the Windows MiniBrowser with real network traffic on coroutine stacks.
- A pointer cast through `unsigned long` in the GC stack scan truncated addresses on 64-bit Windows (LLP64); it uses `unsigned long long` now.
- **Not done**: AVIF pixels (v0.15 recognises the files, the AV1 still-picture decoder is stage 2), 3D transforms, coroutines on real Windows (opt-in code exists, never run there).
- Checks that passed for this release: JS suites (10) on x86-64, AArch64 (qemu) and the Windows switch on Linux (`tests/coro_arch.sh`), layout (with opacity and matrix cases), no-libc, image tests (progressive JPEG, animated GIF/WebP, lossy WebP; 55 cases, 0 failures), network/forms/selection/animation suite (60, also under ASan/UBSan), `tls_e2e.sh` (17), CSS and image fuzzing under ASan/UBSan, zero compiler warnings. Not verified: real Windows and macOS builds (`browser/mb_win32.c` has never been compiled), real ARM hardware, real internet sites and bundles.

## What is new in v0.13 - real coroutines, text selection, SVG images, lossless WebP

- **`await` really suspends** (`src/mwe_js_async.h`): every async function and generator runs on its own C stack (1 MB, committed lazily; up to 128 live at once) with a few instructions of assembly for the switch (x86-64 System V: Linux, BSD, macOS/Intel; AArch64 and, opt-in, Windows x64 since v0.14, see below). `await` registers a reaction on the promise and switches back to the caller; the reaction switches back in as a microtask. So an async function runs synchronously up to its first `await` and then yields exactly like a browser, timers/rendering/input keep running while a `fetch()` is pending (test: 1.2 s `await fetch()`, longest `mb_tick` 3 ms), and the microtask ordering matches Node (`tests/js/coro.js`, 51 lines, byte-identical to Node's output, also under GC stress and ASan). Generators are lazy (`next(v)` sends values, `return()`/`throw()` with `finally`, `yield*`, infinite generators, `for...of` closes them on `break`), async generators and `for await` work, `Map`/`Set` accept generators. The GC scans every coroutine stack; suspended generators that nobody references are reclaimed. **On other CPUs (ARM, Windows) the v0.12 behaviour remains** (await pumps the event loop, generators run eagerly): the engine detects this at compile time (`JCO_ASM`).
- **Text selection and clipboard** (`src/mwe_select.h`, `mb_mouse_*`, `mb_key_ex`): drag to select page text, double-click a word, triple-click a line, Shift+arrows (also Home/End), Ctrl+A, Ctrl+C / Ctrl+X / Ctrl+V; highlighted behind the glyphs; copied text keeps line and paragraph breaks and word spacing. Form fields have their own selection (drag, double-click word, triple-click all, Shift+arrows, Ctrl+Left/Right by word, typing replaces it, cut/copy/paste). Dragging past the window edge scrolls. A drag never follows a link. Platform side: `mb_plat_clipboard_set/get` (headless host: in-memory; Win32: `CF_UNICODETEXT`, **not compiled here**).
- **SVG images**: `<img src="x.svg">`, `data:image/svg+xml` (base64 or percent-encoded) and CSS `url(x.svg)` use the SVG rasterizer (drawn on white and on black to recover the alpha channel). Intrinsic size from width/height, else viewBox, else 300x150.
- **WebP lossless** (VP8L) is decoded bit-exactly (all transforms, colour cache, meta prefix codes, alpha), including the first frame of an animation placed on its canvas; the browser now advertises `image/webp`. **Lossy WebP (VP8) and AVIF are NOT supported yet** (they show as broken images).
- Fixed: `Map`/`Set` constructors ignored generators and other iterables; `for...of` over generators/iterators was eager.
- Tests: `tests/js/coro.js` (+ GC stress), network suite 42 cases (await-UI, 13 selection/clipboard cases), WebP cases in `tests/img/run.py` (nine exact comparisons with Pillow, palette-size fuzz, 400 corrupted files under ASan/UBSan).

**Not done (next)**: lossy WebP (VP8), AVIF, CSS `animation`/`transition`/`@keyframes`, rotate/scale/matrix transforms, coroutines on ARM/Windows, Ctrl+Left/Right word moves in page text.

## What is new in v0.12 - memory, no C library, SVG, sticky, transform

- **Static memory 150 MB -> 2.4 MB** (`size` of the headless browser; the CLI engine 117 MB -> 2.5 MB). The engine no longer owns big arrays: the host lends memory with `mwe_set_alloc()` (zero-filled, calloc-style) and the browser with `mb_plat_alloc()`. Lent on demand: document arena/layout buffers (first `mwe_load`), JavaScript heap (16 MB, only for pages with scripts; `-DMWE_JS_HEAP_MB=` to change), glyph cache (first glyph), each decoded image and decoder scratch (only while decoding), response buffers (start at 64 KB, grow per request, freed when delivered), TLS contexts (~230 KB, per connection), the 8 MB cache (first entry). A typical page now runs inside a 50 MB address-space limit (v0.11 needed >120 MB). Out of memory no longer crashes: `mwe_load()` returns -1 and the browser says so; images that do not fit simply fail.
- **No C library**: `tests/nolibc.sh` proves it. The engine, the TLS stack and the browser core build with `-ffreestanding -nostdlib` and leave no undefined symbol except the host interface (`mb_plat_*`, now including `mb_plat_readfile`), at every optimization level, and include no libc header. The `mwe` command-line tool also builds as a static executable linking against nothing (`-DMWE_NOLIBC -ffreestanding -fno-builtin -nostdlib -static`, Linux x86-64, raw system calls). `mb_shot.c` (headless test host) and `mb_win32.c` are the host layers: they use the C library / Win32 because DNS, sockets and threads must come from the OS.
- **Inline `<svg>`** (`src/mwe_svg.h`): rect (rounded), circle, ellipse, line, polyline, polygon, path (all commands incl. arcs), g, use, nested svg, viewBox + preserveAspectRatio, transform, fill/stroke/opacity/fill-rule, currentColor, gradients as their first stop colour. No text, filters, masks, clip-path, patterns, dashes, `<style>` sheets for svg elements, `<img src=x.svg>`.
- **`position: sticky`** (top threshold, stays inside its containing block), **`transform: translate/translateX/translateY`** (px, em, %; scale/rotate/skew are ignored).
- Fixed: the GC mark-bitmap clear count after the buffers became pointers (caught by `-Wsizeof-pointer-div`).
- Tests: `tests/layout/run.sh` (z-index, transform, sticky, svg), `tests/nolibc.sh`, `tests/net/run.sh` (28), JS 9 suites (also under GC stress + ASan), SVG fuzzing under ASan/UBSan (300 mutated documents), allocation-failure injection (`MB_FAIL_ALLOC=N` with `mb_shot`).

**Not done (next)**: WebP/AVIF decoding, `await` that really suspends (coroutines), CSS animations/transitions, scale/rotate transforms, text selection/copy, a real drop-down list, `<img src=x.svg>`.

## What is new in v0.11 - forms, cookies, stacking

- **Forms you can use** (`src/mwe_forms.h`): click a text field or `<textarea>` to focus it (focus ring via `:focus`), type (UTF-8, `maxlength`, `type=number` filtering, password bullets), caret movement with Left/Right/Home/End/Up/Down, Backspace/Delete, paste, Tab/Shift+Tab between fields. `<select>`: a click or Up/Down cycles the options. Checkboxes/radios as before. Values live in the DOM, so scripts read `.value`; `input`, `change`, `focus`, `blur` and `submit` events fire. Submit with Enter or a submit button: GET puts the fields in the query, POST sends a urlencoded body (the new page replaces the old one; reload re-sends nothing - it re-requests with GET).
- **Cookies** (`browser/mb_cookie.inc`): Set-Cookie from every response and a Cookie header on every request; Domain, Path, Expires, Max-Age, Secure, HttpOnly, SameSite. `document.cookie` works (HttpOnly hidden; scripts cannot create HttpOnly cookies). Third-party cookies are accepted only with `SameSite=None; Secure`; Lax/Strict cookies are not sent on cross-site subresource requests.
- **`z-index` / stacking**: positioned boxes (relative/absolute/fixed) are painted by z-index (negative below normal flow, auto/0 above it), with stacking contexts for nested z-indexes (two levels are compared exactly; deeper nesting is approximated). Hit-testing follows the paint order.
- Tests: `tests/net/run.sh` is now 28 cases (forms, cookies added).

**Limitations**: no text selection or clipboard copy, no IME, no `<input type=file/date/color/range>`, `<select multiple>`, no real drop-down list; the caret is a `|` character drawn inside the text (no blinking); clicking sets the caret position only for single-line fields. Cookies are not saved to disk and there is no public-suffix list. `z-index` does not support `isolation`, `opacity`/`transform` creating contexts, or more than two nested levels exactly. POST pages are not re-sendable (reload/back use GET). Not done in v0.11 (next): SVG, WebP/AVIF, `position: sticky`, `transform`, CSS animations/transitions, `await` coroutines.

## What is new in v0.10 - asynchronous loading

MiniBrowser no longer freezes while it loads. Nothing in the browser waits on the network any more:

- **Request state machine** (`browser/mb_net.inc`): `QUEUED -> CONNECTING -> TLS handshake -> SENDING -> RECEIVING headers -> RECEIVING body -> COMPLETE/FAILED/CANCELLED`, advanced a little by every `mb_tick()` (10 ms budget). Sockets are non-blocking; DNS + connect run in a worker thread (`mb_plat_connect`). Up to 6 TLS connections at once (the TLS stack now keeps one context per connection).
- **Priority queue**: page 0, stylesheets 1, scripts 3, script requests (`fetch`/XHR) 2, visible images 4, other images 5, `async` scripts 6. Identical stylesheet/script/image requests in flight are merged.
- **Partial rendering**: the HTML is shown as soon as it arrives; stylesheets are applied in document order as they arrive; scripts run once all stylesheets and non-`async` scripts have arrived or failed; each image re-lays the page out (coalesced, at most every 30 ms). Images that are hidden or far below the fold are requested later.
- **`fetch()` / `XMLHttpRequest` are truly asynchronous** (Promise resolved/rejected when the host reports back, microtasks run right after); `AbortController`, `xhr.abort()` and `xhr.timeout` cancel the connection. While a script `await`s a pending Promise the engine polls the network (see Limitations).
- **Safety limits**: timeouts for connect+TLS (12 s), headers (20 s), body stall (15 s), whole request (60 s page / 45 s subresource); 5 redirects; response size limits (page 1 MB, stylesheet 256 KB, script 1 MB, image/other ~2 MB); TLS failures reported; opening a new address cancels everything still in flight; an 8 MB in-memory cache for stylesheets/scripts/images (`Cache-Control: no-store/no-cache/private` respected, default 5 min, reload clears it).
- **Fixed (v0.9 bug)**: JavaScript failed to parse on the second scripted page of a session (the AST arena was reused without zeroing).
- Tests: `bash tests/net/run.sh` (20 cases against a deliberately misbehaving local server) and `PORT=18443 bash browser/tests/tls_e2e.sh` (17 TLS cases, now over the non-blocking stack).

**Limitations (honest list)**: `await` cannot suspend the interpreter, so a page that `await`s a network Promise is still unresponsive until that request finishes (bounded by the timeouts; the network keeps progressing meanwhile). One TLS handshake is one uninterruptible crypto step (about 0.2 s on a laptop-class CPU in the sandbox): the window can hitch once per new HTTPS host connection. Image decoding is synchronous (one image per tick). Progressive display of a half-received HTML document is not implemented. Not verified: real internet sites, the Windows build (`mb_win32.c` was rewritten for non-blocking sockets but never compiled here), macOS.

## What is new in v0.9 - towards modern websites

**JavaScript** (`src/mwe_js*.h`; the probe `tests/js/probe.html` goes from 30 to 55 of 59 checks, and `tests/js/modern.js` /
`async.js` produce exactly Node's output):
- `Promise` (spec ordering, thenables, all/allSettled/race/any/finally), `queueMicrotask`, `async`/`await`,
  `for await`, async arrows/methods, generators (`function*`, `yield`, `yield*`), `Symbol` (+ `Symbol.iterator`,
  `asyncIterator`, `toPrimitive`), custom iterables, class fields / `#private` members / `static {}` blocks,
  tagged templates (`strings.raw` equals the cooked strings), `Proxy` (get/set/has/deleteProperty/ownKeys) and `Reflect`,
  `Error` `cause`, `AggregateError`
- web APIs (written in JavaScript, `src/mwe_js_prelude.js`): `fetch` / `Request` / `Response` / `Headers`,
  `XMLHttpRequest`, `URL` / `URLSearchParams`, `AbortController`, `IntersectionObserver` (reports every target visible once, so lazy
  loaders run) / `ResizeObserver` / `MutationObserver` (no-op), `matchMedia`, `customElements` (registry only), `structuredClone`,
  `btoa`/`atob`, `TextEncoder`/`TextDecoder`, `Intl` (en-US only), `Array`/`Object`/`String` ES2019-2023 additions, `<template>.content`
- the host supplies network access through `mwe_js_set_fetch()`; MiniBrowser connects it to its HTTP(S) stack (HSTS, mixed-content
  blocking and certificate checks apply; CORS is **not** enforced, cookies are not sent)

**Semantics that differ from browsers** (the interpreter is a tree walker without coroutines):
- `await` does not suspend: it runs queued microtasks and timers until the promise settles. Values and errors are right, but an async
  function runs to completion before its call returns, so code after the call runs *later* than in a browser
- a generator body runs eagerly on the first `next()`/iteration and its values are buffered: `next(x)` input is ignored and an
  infinite generator ends with a RangeError after 100000 values
- symbols are unique strings; typed arrays are plain arrays (no element wrapping, no `instanceof`, no shared buffers)
- no `BigInt`, no regular-expression named groups / lookbehind / `\p{...}`, no ES modules (`import`), no `async` generators that
  interleave, no `Proxy` for functions, no `Worker`/`WebSocket`/`localStorage` quota

**CSS**: `background-image: url()` with `background-size` (cover/contain/length/%), `background-position`, `background-repeat`;
grid rewritten: `grid-template-areas` + `grid-area`, `grid-column` / `grid-row` lines and spans, row spans, `grid-auto-rows`,
`repeat(auto-fit | auto-fill, minmax())` with true `auto-fit` collapsing; CSS counters (`counter-reset/-increment/-set`,
`counter()`, `counters()`, decimal / alpha / roman); `text-overflow: ellipsis`

**HTML**: `<picture>` / `<source>` (`type`, `media`) and `srcset` (`w` and `x` descriptors) choose the image source

Still missing for many modern sites: inline `<svg>`, `<video>`/`<audio>`/`<canvas>`, web fonts, `z-index` stacking, `position: sticky`,
`:has()`, `::first-letter`, CSS animations/transitions, ES modules, WebSocket/Worker, WebP/AVIF. Pages built on React/Vue/Angular bundles
may run or may not: the engine now covers much of what they need, but it is not a conformant browser and has not been tested against them.

## What was new in v0.8

- **Root certificates: 142** (was 116) in two tiers, listed with SHA-256 in `roots/ROOTS.txt` and at
  `about:roots` in the browser. *Core* (116): the current Mozilla program. *Legacy* (26): roots from an
  older Mozilla bundle (pip 24.0's vendored certifi) that the current Mozilla bundle no longer contains,
  e.g. DigiCert Global Root CA, GlobalSign Root CA, Go Daddy/Starfield Class 2, COMODO, GTS R2, Trustwave,
  QuoVadis, SwissSign. They were filtered: no expired roots and no roots with a known distrust-after
  (Entrust, AffirmTrust, Chunghwa ePKI; `roots/LEGACY_EXCLUDED.txt`). **Why Mozilla removed each legacy root
  was not verified here**, and every extra root is extra trust: build with `-DMB_NO_LEGACY_ROOTS` for
  the strict current-Mozilla set
- **Modular source**: `mwe.c` (2,300 lines) is split into 16 modules in `src/` and `minibrowser.c` into 6
  in `browser/` (one translation unit built from `.inc` modules, see `src/README.md`); the preprocessed
  output and all test renderings are byte-identical to v0.7
- **CSS**: `object-fit` (fill, contain, cover, none, scale-down) for images; `place-items`,
  `place-content`, `place-self`; logical sizes (`inline-size`, `block-size`, `min-/max-inline/block-size`);
  `overflow-wrap: anywhere`
- **Bug fix**: `align-items` in a fixed-height flex row never centered vertically (the container height was
  overwritten by the items' own layout); fixed
- Not supported (unchanged): see the lists under v0.7

## What was new in v0.7

- **Root certificates: 116** (was 82) from the Mozilla program (python-certifi 2026.10.19): 78 RSA and
  38 ECDSA (P-256/P-384) roots, generated and audited by `tools/gen_roots.py`; `roots/ROOTS.txt` lists
  them with SHA-256. Mozilla has since *removed* 13 roots that v0.6 still carried (older DigiCert,
  GTS R2, COMODO, Trustwave and emSign roots, see `roots/REMOVED.txt`); servers whose chain ends in one of
  those no longer validate, exactly as in current Firefox. The one unsupported root (ECDSA P-521) is in
  `roots/SKIPPED.txt`
- **Images**: `<img>` renders PNG (all colour types and depths, Adam7), JPEG (baseline/sequential, 4:4:4,
  4:2:2, 4:2:0, grey), GIF (animation, transparency, interlace) and BMP (1/4/8/24/32-bit) from `data:`
  URIs, files and HTTP(S) (`src/mwe_img.h`, no dependencies; checked pixel for pixel against Pillow by
  `tests/img/run.py`). Images scale with `width`/`height`/CSS, keep their aspect ratio with
  `height:auto`, honour `max-width:100%`, `border-radius` and alpha; a broken image shows its `alt` text.
  API: `mwe_image_count/src/state/set/fail`
- **CSS**: `:is()` / `:where()` selector lists, `aspect-ratio`, `text-shadow` (first shadow, no blur),
  plus the v0.6 additions
- Not supported: arithmetic JPEG, CMYK JPEG, SVG,
  `srcset`/`<picture>`, lazy loading, CSS `background-image: url()`, `object-fit`

**CSS/HTML coverage is broad but not complete** - "perfect" support would take a full browser. Missing
among the common features: `z-index` stacking, CSS counters, `::first-letter`/`::first-line`, `:has()`,
`@font-face`, `@keyframes`/transitions (static render), multi-column layout, `text-overflow: ellipsis`,
`position: sticky`, bidirectional text and complex scripts (Arabic, Indic, Thai).

## Library API

```c
#include "mwe.h"
mwe_load(html_buffer, length);          /* parse (buffer is edited in place, must stay valid) */
mwe_viewport_h(600);                    /* optional: viewport height for vh units */
int h = mwe_layout(viewport_width);     /* cascade + layout; returns document height; call again on resize */
mwe_paint(pixels, stride, x, y, w, h);  /* render a document rect as 0x00RRGGBB */
const char *href = mwe_link(x, y, &n);  /* link under a point, or NULL */
mwe_click(x, y);                        /* toggles <details>; returns 1 if you must re-layout */
mwe_stylesheet(i, &n); mwe_add_css(css, n);   /* host-side loading of <link rel=stylesheet> */

/* JavaScript */
mwe_script(i, &n); mwe_add_js(i, text, n);    /* host-side loading of <script src=...> */
mwe_js_time(unix_ms, mono_ms); mwe_js_url(url);
if (mwe_js_run()) { /* scripts changed the page */ }   /* runs all scripts, DOMContentLoaded, load */
int h = mwe_layout(w);                                    /* ...then lay out again */
r = mwe_event_click(x, y);              /* mousedown/mouseup/click; bit0 = re-layout, bit1 = preventDefault() */
mwe_event_key("keydown", "ArrowLeft");  /* key events go to <body> and bubble */
mwe_js_tick(mono_ms);                   /* run due setTimeout/setInterval/requestAnimationFrame callbacks */
mwe_js_log(&n);  mwe_js_alert(&n);  mwe_js_nav(&n);   /* console output, alert() text, location changes */
```
Scripts run once, after the whole document is parsed (like `defer`); `mwe_js_run()` is a no-op for pages
without scripts. The CLI runs the scripts, advances virtual time by one second (so `setTimeout` callbacks
fire), prints `console.log` output to stderr, and then renders.

## Supported (v0.13)

**HTML5** - tags, attributes, comments, implied end tags (`p`, `li`, `dt`/`dd`, `tr`/`td`/`th`,
`thead`/`tbody`/`tfoot`, `option`), void elements, raw-text elements (`style`, `script`, `textarea`),
named (109) and numeric entities, `<title>`, `hidden`. Rendered elements: sectioning and text-level
elements, headings, lists (`ul`/`ol` with `start`/`type`, `dl`), `blockquote`, `pre`, `hr`, `br`/`wbr`,
`mark`, `del`/`ins`/`s`, `sub`/`sup`, `q`, `small`/`big`, tables (`colspan`, `rowspan`, `caption`,
`thead`/`tbody`/`tfoot`), `details`/`summary` (clickable through `mwe_click`), `fieldset`/`legend`,
form controls drawn statically (`input` types, `checkbox`, `radio`, `button`, `select`, `textarea`),
placeholders for `img`/`iframe`/`video`/`canvas` (alt text, no decoding), and presentational attributes
(`bgcolor`, `align`, `valign`, `border`, `cellpadding`, `cellspacing`, `width`, `height`, `font color/size`).

**CSS3 selectors** - type, class, id, `*`, attribute selectors (`=`, `~=`, `|=`, `^=`, `$=`, `*=`),
combinators (descendant, `>`, `+`, `~`), `:first-child`, `:last-child`, `:only-child`, `:nth-child()`,
`:nth-last-child()`, `:nth-of-type()`, `:first-of-type`, `:last-of-type`, `:only-of-type`, `:empty`,
`:root`, `:not()`, `:link`, `:checked`, `:disabled`, `:enabled`, `::before` / `::after` with `content`.
Rules with `:hover`, `:focus`, `:active` and similar cannot apply to a static page and are dropped.

**At-rules and values** - `@media` (width/height/min/max, `screen`/`all`, color-scheme, reduced-motion,
hover/pointer), `@supports` (positive conditions), `@layer` (flattened); `var()` with fallbacks and
custom properties; `calc()`, `min()`, `max()`, `clamp()`; units `px em rem % vw vh vmin vmax ch ex pt pc in cm mm q`;
colors `#rgb #rgba #rrggbb #rrggbbaa rgb() rgba() hsl() hsla()`, all 148 named colors, `transparent`,
`currentcolor`; `!important`; `inherit`; external stylesheets through the host.

**Layout and painting** - block flow with margin collapsing, inline flow with wrapping and baseline
alignment, `inline-block`, **flexbox** (row/column, wrap, grow/shrink/basis, justify-content, align-items,
align-self, gap, order, auto margins), **grid** (fixed / `fr` / auto tracks, `repeat()`, `auto-fill` and
`auto-fit` with `minmax()`, gap, column span, row-major auto-placement), **tables** (auto layout,
spans, border-spacing, approximate border-collapse, vertical-align), `float` / `clear`,
`position: relative | absolute | fixed`, `overflow: hidden`, `box-sizing`, min/max sizes, per-side borders
(solid, dashed, dotted), `border-radius`, `box-shadow` (outer), `linear-gradient()`, `opacity`,
`text-transform`, `letter-spacing`, `white-space`, `line-height`, `vertical-align`, `list-style-type`
(disc, circle, square, decimal, alpha, roman), bold, synthesized italic, underline, line-through.

## JavaScript subset

A tree-walking interpreter (`src/mwe_js.h`, included by `mwe.c`; about 3,900 lines) with a mark/sweep
garbage collector (precise for heap objects, conservative for the C stack, so it can run in the
middle of a script). Strings are UTF-8; `length`, indexing, `slice` and friends count code points
(an astral character counts as 1, not 2). Numbers print exactly like V8 (shortest round-trip digits,
exact `toFixed`); the regression tests compare against Node.js output.

**Language** - `var`/`let`/`const` with block scoping and per-iteration `let` bindings, hoisting,
functions, arrow functions, default / rest parameters, spread, destructuring (arrays, objects, defaults,
rest, in declarations, parameters, `for...of` and assignments), template literals, classes (`extends`,
`super`, static members, instance fields, getters and setters), object-literal getters / setters,
closures, `this` / `bind` / `call` / `apply`, `new`, `instanceof`, `in`, `delete`, `typeof`, optional
chaining, `??`, logical assignment, `**`, labels, `switch`, `try` / `catch` / `finally`, `for`,
`for...in`, `for...of` (arrays, strings, `Map`, `Set`), comma operator, automatic semicolon insertion.

**Built-ins** - `Object` (keys, values, entries, assign, create, defineProperty incl. accessors, ...),
`Array` (30+ methods incl. `sort`, `flat`, `findLast`), `String` (incl. `padStart`, `replaceAll`, `at`,
`localeCompare` by code point), `Number` (`toFixed`, `toPrecision`, `toExponential`, radix `toString`),
`Math`, `JSON`, `Date` (UTC only), `Map` / `Set` / `WeakMap` / `WeakSet` (linear lookup), `Error` types,
`RegExp`, `console`, `encodeURIComponent` / `decodeURIComponent`, `parseInt` / `parseFloat`,
`structuredClone` (JSON-based), `localStorage` / `sessionStorage` (see v0.15), `performance.now`.

**Regular expressions** - a backtracking matcher: classes, `\d\w\s\b`, groups (capturing, `(?:)`,
named), alternation, greedy / lazy quantifiers, `{n,m}`, back-references, lookahead, flags `g i m s y`;
`test`, `exec`, `match`, `matchAll`, `replace` (`$1`, `$&`, callbacks), `replaceAll`, `split`, `search`.
Backtracking is capped, so catastrophic patterns fail instead of hanging.

**DOM** - `document` (`getElementById`, `querySelector(All)` using the engine's own selector matcher,
`createElement`, `createTextNode`, `createDocumentFragment`, `title`, `body`, ...), nodes (attributes,
`id`, `className`, `classList`, `style.*` and `cssText`, `dataset`, `value`, `checked`, `innerHTML`,
`outerHTML`, `textContent`, `insertAdjacentHTML`, tree navigation, `append` / `prepend` / `before` /
`after` / `remove` / `replaceWith` / `cloneNode`, `matches` / `closest`, `getBoundingClientRect`,
`offsetWidth` ...), `window` (`innerWidth`, timers, `getComputedStyle` for inline styles, `alert`),
`location` (read, `href =`, `assign`, `reload`), events (`addEventListener`, `on*` properties **and
inline `onclick="..."` attributes**, bubbling, `preventDefault`, `stopPropagation`, `Event`,
`CustomEvent`, `dispatchEvent`), `setTimeout` / `setInterval` / `requestAnimationFrame`. A click that
lands on an unchecked checkbox or radio button toggles it.

**Safety** - a step budget (20 M steps per script, handler or timer callback) aborts runaway loops, the
call depth is limited to 256, and running out of JS heap (24 MB) raises a `RangeError`. Uncaught
errors are reported on the console output instead of stopping the page.

## Limitations

- **JavaScript is a subset**: no `BigInt` or `Worker` / `WebSocket`, no regular-expression named groups / lookbehind /
  `\p{...}`, inline `onclick="..."` attributes are not executed (use `addEventListener`), module code is not strict
- AVIF images are not drawn yet; SVG has no text, filters, masks, clip paths or gradients; no `@font-face`
- Latin, Greek, Cyrillic, Simplified Chinese (GB2312) and Korean (KS X 1001) text only: other scripts, Japanese kanji outside GB2312, Greek with tonos and emoji render as `?`; no kerning, no
  monospace face (`pre` and `code` use the proportional font), no bidi / RTL
- No 3D transforms, `animation-play-state`, `steps()`, animation / transition events, filters, `text-shadow`, `outline`,
  radial / conic gradients, inset or multiple shadows, subgrid
- `position: fixed` behaves like `absolute` in a static layout
- Capacity limits: 1 MB of HTML in the CLI, 16 MB arena, about 80,000 paint items, 64 flex / grid
  items per container, 16 table columns, 256 cells and 128 rows per table

## MiniBrowser

[`browser/`](browser/README.md) contains **MiniBrowser**, a standalone desktop browser built on this
engine (Win32 + a portable core) with HTTP and verified HTTPS (TLS 1.3 and 1.2). It is **not** MiniWeb.

## Project layout

```
mwe.c, mwe.h            engine entry point (CLI when built without -DMWE_LIB; includes src/*.inc) and its public API
src/                    engine modules (see src/README.md); src/mwe_font.h generated font data, src/mwe_js.h JavaScript engine, src/mwe_img.h image decoders
tools/genfont.py        TTF -> src/mwe_font.h converter (needs fonttools; build-time only)
tests/                  JavaScript regression tests (`sh tests/js/run.sh`) and the jt.c event/timer driver
fonts/                  font licenses and notes
browser/                MiniBrowser (modules mb_*.inc; browser/tls: TLS 1.3 / 1.2 client and crypto)
roots/                  trusted root list (ROOTS.txt), legacy/skipped/excluded lists, source PEM bundles
test.html, test2.html   sample pages (test2.html exercises the dev2 features; browser/tests/pages/js_demo.html the JS)
.github/workflows/      CI (Linux, Windows, macOS)
```

## License

Copyright (C) MiniWebEngine contributors.

This program is free software: you can redistribute it and/or modify it under the terms of the GNU
General Public License version 3 **only**, as published by the Free Software Foundation. See
[LICENSE](LICENSE) for the full text. This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE.

Embedded font outlines are under the SIL Open Font License 1.1 (see `fonts/`).

SPDX-License-Identifier: `GPL-3.0-only`

Embedded font: Noto Sans CJK SC (Copyright 2014-2021 Adobe; Noto is a trademark of Google Inc.)
under the SIL Open Font License 1.1. See
[NOTICE.md](NOTICE.md); the notices must be kept with any redistribution.
