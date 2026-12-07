# oat_tui_dashboard

`oat::tui` on a real terminal: a resizable dashboard with a server table, a
sparkline, a gauge, an event log and a small tile map drawn with image
placements (Kitty graphics, Sixel or half blocks).

`oat_tui` does no I/O, so the example brings its own small platform layer:
`console.h`, implemented by `console_posix.cpp` (Linux, macOS) and
`console_windows.cpp` (Windows 10 1809 or later). It links `oat` and
`oat_tui` only, no OS backend.

## Layout of the code

- `dashboard.h`, `dashboard.cpp`: the application in the convention described
  at the top of `oat/tui/terminal.h`. `Model` is a plain struct;
  `update(model, msg, commands, a)` switches on `msg.kind` and never draws;
  `view(model, frame)` draws and never changes the model. `layout()` is shared
  by both, so mouse hits in `update` agree with what `view` drew. The tiles are
  16x16 pixel art generated in code.
- `main.cpp`: the loop. Console bytes go into `Input`; every message passes
  `Detect::on_msg` first (it takes the terminal's replies, even late ones) and
  the rest go to `update`. Ticks drive the simulation, `detect.poll` and
  `input.flush`. Once detection is over the `Terminal` is created and the tiles
  are registered with `add_image`. Before each frame, `sync_scene` turns the
  model's map into `place` / `move_placement` / `set_placement_image` /
  `remove_placement` calls, and `sync_graphics` applies a change of graphics
  mode. The terminal is restored on every way out: normal exit, a signal, an
  `atexit` safety net and a failed assertion.
- `console_*.cpp`: raw mode, window size, waiting for input with a timeout, a
  monotonic clock, and a write that loops until everything is written.

## Build and run

```sh
cmake -S . -B build -G Ninja -DOAT_BUILD_TUI=ON -DOAT_BUILD_OS=OFF -DOAT_BUILD_EXAMPLES=ON
cmake --build build --target oat_tui_dashboard
./build/examples/tui_dashboard/oat_tui_dashboard
```

It needs a terminal on stdin and stdout, at least 64x20 cells.

## Flags

| Flag | |
| --- | --- |
| `--graphics=auto` | use what the terminal reports (default) |
| `--graphics=kitty`, `--graphics=sixel`, `--graphics=none` | the detection queries are still sent, but this mode is used. Sixel needs the cell size in pixels; without it the example says so (status line and log) and uses half blocks |
| `--mouse`, `--no-mouse` | report mouse clicks (default), or leave the mouse to the terminal |
| `--help` | usage |

## Keys

| Key | |
| --- | --- |
| `q`, Ctrl+C | quit |
| Tab, Shift+Tab, `1` `2` `3` | switch tabs (Dashboard, Log, Help); clicking a tab works too |
| Up, Down, `j`, `k`, PageUp, PageDown, Home, End | select a server; a click on a row or the wheel over the table also works |
| `g` | cycle the graphics mode among those available: half blocks, Sixel (if reported, or forced, and the cell size is known), Kitty (if reported or forced) |
| `m` | draw the map as application glyphs instead of image placements |
| `b` | sparkline in eighth blocks or braille |
| Ctrl+L | redraw everything |

A click on a map tile changes it (grass, water, stone). Keys, clicks, pastes
(size, truncation, the first bytes) and resizes are written to the event log.

## What to look for

**Kitty or Ghostty (Kitty graphics).** The header says `kitty` and the cell
size. The map shows crisp 16x16 tiles, two cells wide and one high, with no
blur (they are uploaded already scaled to the placement's pixel size). A red
flag moves every second; only the two changed tiles are re-pointed, nothing is
uploaded again. `g` goes to half blocks: every image must disappear at once,
with no leftover pixels; `g` again brings them back. Resize the window: the
map follows its panel, and below 64x20 the screen says it is too small and no
image stays behind. Switching tabs must remove the images, and coming back
restore them.

**Windows Terminal 1.22 or later (Sixel).** The header says `sixel` and
`cell 10x20` (Windows Terminal always reports a 10x20 cell, and draws Sixel on
that virtual cell, so the tiles must line up with the cells at any font size).
Tiles are drawn once; only changed tiles are redrawn. Check that text next to
the map is never erased by a tile, that `g` to half blocks and back leaves no
stale pixels, and that non-ASCII keys (é, €, an emoji) appear correctly in
the log, as does a paste.

**xterm.js with the image addon.** It answers for Sixel and also has
alpha-quality Kitty support; if Kitty is chosen and looks wrong, `g` cycles to
Sixel.

**`--graphics=none`, or a terminal without graphics.** The map is drawn as
half blocks, about two pixels per cell: each tile is a 2x2 smudge of its main
colour, which is why `m` exists. With `m` the map is drawn as coloured glyphs
(`,.` grass, `~~` water, a stone pattern, a red triangle for the flag): what an
application that wants a readable map without graphics would do.

**Everywhere.** `q` leaves the terminal as it was: main screen back, cursor
visible, echo and line editing restored. So does killing the process with
SIGTERM or closing the window.
