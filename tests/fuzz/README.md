# Fuzzing

libFuzzer harnesses for `oat::tui` and the address checks of the posix
sockets: the code that reads terminal input, pasted text, player names and
chat lines from outside the process.

## Building and running

They need Clang with libFuzzer, and a Debug build, so oat's asserts and heap
statistics are on. The oat libraries are built with coverage, ASan and UBSan
too, so use a build directory of their own:

    CXX=clang++ cmake -S . -B build-fuzz -G Ninja -DCMAKE_BUILD_TYPE=Debug \
      -DOAT_BUILD_OS=OFF -DOAT_BUILD_POSIX=ON -DOAT_BUILD_TUI=ON -DOAT_BUILD_FUZZ=ON
    cmake --build build-fuzz

Each harness is `build-fuzz/tests/fuzz/fuzz_<target>`. Run one on a corpus
directory, for example for five minutes on four cores:

    mkdir -p build-fuzz/corpus/input
    UBSAN_OPTIONS=halt_on_error=1 build-fuzz/tests/fuzz/fuzz_input build-fuzz/corpus/input \
      -max_total_time=300 -fork=4 -max_len=4096 -print_final_stats=1

Useful `-max_len`: 4096 for `input` and `detect`, 1024 for `text`, 2048 for
`image`, 64 for `address`, 512 for the scripts (`render`, `placement`).
Keep corpora and crash files under a `build-*` directory, which git ignores.
To check a crash file, pass it instead of the corpus; add
`-minimize_crash=1 -runs=20000` to shrink it. A tripped `OAT_ASSERT` aborts,
so it counts as a finding. A fix gets a regression test in the matching
`tests/test_*.cpp`, with the minimized input written out as bytes.

## What they cannot find

A harness reports a crash, a sanitizer error, or a check written in it, and
nothing else. A parser that stops producing messages but stays well behaved
passes unless a check asks for the message. They run one thread on one
system, so they say nothing about races or about what macOS does
differently, and they cover `oat::tui` and the address checks, not the rest
of the posix backend. When a defect turns up some other way, ask which
property would have caught it and add that property here.

## What each checks

The first bytes of an input configure the run and the rest is a script or
data. The harnesses only make calls that meet the documented preconditions.

- `fuzz_input`: bytes into `tui::Input`, split into feeds with flushes and
  clock steps chosen by the input, and small timeout and `paste_cap` values.
  Every message is well formed (enums in range, key codepoints are Unicode
  scalar values, mouse fields in range); paste bytes lie in the feed, the
  parser or the end marker, never total more than `paste_cap`, and a paste
  ends with exactly one `last` chunk before any other message. A late flush
  leaves nothing pending, and then, outside a paste, a key fed to the parser
  comes back as that key: whatever came before, it is listening again. Fed whole or split, with no time passing, the
  bytes give the same messages.
- `fuzz_detect`: the same stream through `Input` and `tui::Detect`, with
  `TERM`, `COLORTERM` and cell hints chosen by the input. Once done the caps
  never change; Sixel needs a cell size and Kitty a Kitty reply; the queries
  are written once, at `begin`, and never again.
- `fuzz_text`: `next_cluster` (advances, stays in the input, width at most 2),
  `text_width` (the sum of the clusters), `wrap_next_line` (advances; a line
  is no wider than the wrap width unless it is one wider cluster), `intersect`
  against its definition, and `Buffer::put`, `set`, `fill`, `set_style` with
  positions and clips anywhere, `set` also with clusters made by hand from
  any bytes. After every call each cell holds at most 20
  bytes of valid UTF-8 with no control, and wide glyphs are whole.
- `fuzz_render`: frames for `Terminal` of any size from 0, with text, every
  widget and `split` on rects anywhere (also past column 65535), cursor moves,
  resizes and invalidates. One sink call per frame, wrapped in the
  synchronized-update mode; the same frame again sends only the wrapper;
  widgets draw inside their rect; `split` gives disjoint rects inside the
  area. A model terminal in the harness replays the output (CUP, SGR, the
  sync and cursor modes, clusters printed as `next_cluster` reads them) and
  must show exactly what was drawn.
- `fuzz_placement`: images and placements added, moved, swapped and removed,
  resizes, invalidates and frames under Kitty, Sixel (with and without a cell
  size) and half blocks. One sink call per frame; an unchanged frame sends
  only the wrapper; every Kitty command is terminated, its chunks are at most
  4096 base64 bytes and all but the last a multiple of 4, and uploads decode
  to the registered pixels; every Sixel image decodes at a shown placement's
  pixel size; `destroy` frees everything.
- `fuzz_image`: `scale_nearest`, `sixel_encode`, `kitty_upload`,
  `kitty_upload_png` and `halfblock` on sizes from 0 to a few hundred pixels.
  Sixel decodes to the image (exact up to 256 colours, the colour cube
  otherwise, transparent pixels untouched); Kitty base64 decodes to the
  thresholded pixels or the PNG bytes; no scratch memory leaks.
- `fuzz_address` (with `OAT_BUILD_POSIX`): the IPv4 and IPv6 shape checks of
  `src/os/posix/address.h` against a strict reference, and `inet_pton`
  against every string taken as IPv4.
