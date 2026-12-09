# Project: a spectrum analyzer in the terminal

Build a live spectrum analyzer with a waterfall in the terminal from `spectrum`, `log_bands`, `peak_hold` and two chart calls.

This chapter draws the spectrum from [the first chapter](01-spectrum.md) on screen, with a waterfall under it: a picture of how the spectrum changed over the last seconds, one row per moment. The drawing is done by `oat::tui`; if you have not read [the terminal guide](../5-tui/README.md) yet, the program still builds and runs, and the parts that use `oat::tui` are pointed out. The sound is made by the program itself, so there is no microphone to set up. For radio instead of audio, [`examples/sdr`](../../../examples/sdr/main.cpp) in the repository is a larger version of this program.

![A terminal window. On top, a bar chart of 64 bars with a wide hump on the left, two narrow peaks in the middle and one on the right, white marks floating above them, and a frequency scale from 55 to 7k underneath. Below it, a waterfall of the same columns in which the peaks leave coloured trails; the trail on the right wanders from side to side.](../../images/guide/math-shot-analyzer.svg "The finished program: the spectrum of the last 43 milliseconds on top, the last two seconds scrolling down below it.")

## What happens each tick

Twenty-three times a second the program makes the next 2,048 samples of its own sound and sends them down a short pipeline. Every stage is one call, and nothing in it allocates.

![A pipeline of six boxes joined by arrows: synthesize makes 2,048 samples, spectrum turns them into 1,024 magnitudes, log_bands into 64 bands, to_levels into 64 levels from 0 to 1, peak_hold keeps 64 falling marks, and the charts draw the bars and add a row to the waterfall.](../../images/guide/math-analyzer-pipeline.svg "One tick. The numbers are how many values each stage hands to the next.")

`spectrum` and `to_levels` are from [the first chapter](01-spectrum.md). The next two sections cover the new calls, `log_bands` and `peak_hold`.

## From bins to bands

<!-- prelude
using namespace oat::math;
static f32 mags[1024];
static f32 levels[64], peaks[64];
-->

`spectrum` returns 1,024 bins spaced evenly, 23.4 Hz apart, from 0 to 24 kHz. Drawn as they are, half the screen would show the range above 12 kHz, where music has next to nothing, and the whole octave of bass notes from 110 to 220 Hz would get five bars. Pitch works by ratios: an octave is a doubling, wherever it starts.

`log_bands` regroups the bins into bands that are equally wide in octaves:

```cpp
f32 bands[64];
log_bands(mags, 48000, 55, 14080, bands);  // spectrum, sample rate, from Hz, to Hz
to_levels(bands, -60);
```

From 55 Hz to 14,080 Hz is eight doublings, so 64 bands means eight bands to the octave. Each band takes the largest of the bins it covers, so that a peak stays a peak however many bins it is grouped with. At the low end a band is narrower than one bin; such a band reads between the two bins on either side of its centre.

![A row of evenly spaced bins on top and a row of bands below. On the left several bands share one bin; in the middle a band covers one or two bins; on the right one band covers many bins and takes the largest of them.](../../images/guide/math-log-bands.svg "Bins are equally wide in hertz, bands in octaves. Low bands are thinner than a bin, high bands gather dozens.")

> [!IMPORTANT]
> Pass `log_bands` the whole spectrum, all `n / 2` magnitudes. It works out the width of a bin from the sample rate and the length of the span, so a slice of the spectrum puts every band in the wrong place.

## Peaks that fall slowly

Two small steps make the display calm enough to read. The bars move half-way to each new value instead of jumping, and a mark stays behind where a bar has been:

```cpp cont
for (u32 b = 0; b < 64; ++b) levels[b] += (bands[b] - levels[b]) * 0.5f;
peak_hold(peaks, levels, 0.02f);
```

`peak_hold(held, now, fall)` lowers every held value by `fall` and lifts it back to `now` wherever that is higher. With a fall of 0.02 a mark takes fifty ticks, about two seconds, to drop the full height.

## The whole program

Make a folder `analyzer`. Its `CMakeLists.txt` asks for two of oat's libraries this time, `oat_tui` and `oat_math`. `OAT_BUILD_OS` stays `OFF`, because `oat::tui` talks to the terminal without oat's OS backend.

```cmake file=math-analyzer/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(analyzer LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
set(OAT_BUILD_TUI ON)
set(OAT_BUILD_MATH ON)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(analyzer src/main.cpp)
oat_use(analyzer tui math LINT src)
target_precompile_headers(analyzer PRIVATE <math.h>)
```

The whole program is one file, `src/main.cpp`. It calls `memmove` and `memcpy`, which `oat/base.h` brings into the namespace `oat`.

```cpp file=math-analyzer/src/main.cpp
using namespace oat;
using namespace oat::tui;
using namespace oat::math;

static constexpr u32 N = 2048;      // samples per transform
static constexpr u32 BANDS = 64;    // bars on screen: 8 octaves, 8 bands to each
static constexpr u32 HISTORY = 48;  // spectra the waterfall keeps: two seconds
static constexpr f32 RATE = 48000;  // samples per second
static constexpr f32 LO_HZ = 55, HI_HZ = 14080;
static constexpr f32 TAU = 6.2831853f;
static constexpr Color DIM = Color::rgb(111, 122, 134);
static constexpr Color HONEY = Color::rgb(255, 166, 48);

struct Model {
  bool quit = false;
  bool paused = false;
  Window window = Window::Hann;
  Fft fft;
  Rng rng = Rng::seeded(7);
  u64 sample = 0;      // samples made so far: the synthesizer's clock
  f32 phase[4] = {};   // where each of the four tones is in its cycle
  f32 samples[N];
  Complex work[N];
  f32 mags[N / 2];
  f32 levels[BANDS] = {};
  f32 peaks[BANDS] = {};
  f32 waterfall[HISTORY * BANDS] = {};
};

// The next N samples of "sound": a bass note, a tune with one overtone, a
// siren that glides up and down, and a little hiss.
static void synthesize(Model& m) {
  static const f32 TUNE[] = {261.63f, 329.63f, 392.00f, 523.25f, 392.00f, 329.63f};
  static const f32 LOUDNESS[4] = {0.5f, 0.4f, 0.15f, 0.1f};
  for (u32 i = 0; i < N; ++i, ++m.sample) {
    f32 seconds = static_cast<f32>(m.sample) / RATE;
    f32 note = TUNE[(m.sample / 24000) % 6];         // changes every half second
    f32 siren = 4000 * exp2f(sinf(seconds * 0.9f));  // between 2 and 8 kHz
    f32 hz[4] = {110, note, 2 * note, siren};
    f32 v = 0.02f * (m.rng.next_f32() - 0.5f);
    for (u32 s = 0; s < 4; ++s) {
      m.phase[s] += TAU * hz[s] / RATE;
      if (m.phase[s] > TAU) m.phase[s] -= TAU;
      v += LOUDNESS[s] * sinf(m.phase[s]);
    }
    m.samples[i] = v;
  }
}

// One tick: new samples in, one more line of spectrum out.
static void step(Model& m) {
  synthesize(m);
  spectrum(m.fft, m.samples, m.window, m.work, m.mags);

  f32 now[BANDS];
  log_bands(m.mags, RATE, LO_HZ, HI_HZ, now);
  to_levels(now, -60);

  for (u32 b = 0; b < BANDS; ++b) m.levels[b] += (now[b] - m.levels[b]) * 0.5f;
  peak_hold(m.peaks, m.levels, 0.02f);

  memmove(m.waterfall + BANDS, m.waterfall, sizeof(f32) * BANDS * (HISTORY - 1));
  memcpy(m.waterfall, now, sizeof(now));
}

static void update(Model& m, const Msg& msg) {
  if (msg.kind == MsgKind::Tick && !m.paused) step(m);
  if (msg.kind != MsgKind::Key) return;
  if (msg.key.key == Key::Esc) m.quit = true;
  if (msg.key.key != Key::Char) return;
  u32 c = msg.key.codepoint;
  if (c == 'q' || (c == 'c' && (msg.key.mods & mod::Ctrl))) m.quit = true;
  if (c == ' ') m.paused = !m.paused;
  if (c == 'w') m.window = m.window == Window::Hann ? Window::None : Window::Hann;
}

static Rect panel(Buffer& f, Rect area, Str title) {
  BlockData b;
  b.title = title;
  b.type = BorderType::Rounded;
  b.border_style = Style{DIM, Color{}, 0};
  return draw_block(f, area, b);
}

static void view(const Model& m, Buffer& f) {
  // Both charts get the same whole number of columns per band, so a bar and
  // the trail it leaves in the waterfall sit in the same columns.
  Rect screen = f.area();
  u32 columns = max(u32{screen.w}, BANDS + 2) - 2;  // inside the borders
  u16 bar = static_cast<u16>(columns / BANDS);      // columns per band, at least 1
  Rect page = centered(screen, static_cast<u16>(bar * BANDS + 2), screen.h);

  Constraint heights[] = {Constraint::fixed(1), Constraint::fill(2),
                          Constraint::fill(3), Constraint::fixed(1)};
  Rect rows[4];
  split(page, Direction::Vertical, heights, rows);
  f.put(rows[0].x, rows[0].y, " analyzer   48 kHz, 55 Hz to 14 kHz",
        Style{HONEY, Color{}, attr::Bold});

  Constraint parts[] = {Constraint::fill(), Constraint::fixed(1)};
  Rect inner[2];
  split(panel(f, rows[1], " Spectrum "), Direction::Vertical, parts, inner);
  SpectrumData bars;
  bars.levels = m.levels;
  bars.peaks = m.peaks;
  bars.bar_width = bar;
  bars.gap = 0;
  bars.peak = Color::rgb(232, 237, 241);
  draw_spectrum(f, inner[0], bars);
  static const Str OCTAVES[] = {"55",  "110",  "220",  "440",
                                "880", "1.8k", "3.5k", "7k"};
  for (u32 o = 0; o < 8; ++o) {
    u16 x = static_cast<u16>(inner[1].x + o * 8 * bar);  // 8 bands to the octave
    f.put(x, inner[1].y, OCTAVES[o], Style{DIM, Color{}, 0});
  }

  HeatmapData fall;
  fall.values = m.waterfall;
  fall.columns = BANDS;
  fall.range = Range{0, 1};
  draw_heatmap(f, panel(f, rows[2], " Waterfall "), fall);

  Str keys = m.window == Window::Hann ? " q quit   space pause   w window: Hann"
                                      : " q quit   space pause   w window: none";
  f.put(rows[3].x, rows[3].y, keys, Style{DIM, Color{}, 0});
}

int main() {
  Allocator h = heap();
  Application app;
  if (!app.open({.tick_ns = 1'000'000'000ull * N / 48000}, h)) return 1;

  static Model m;   // 40 KB that need not be on the stack
  m.fft = Fft::create(N, h);
  for (u32 i = 0; i < HISTORY; ++i) step(m);   // start with a full waterfall

  Msg msg;
  while (!m.quit && app.wait()) {
    while (app.next(msg)) update(m, msg);
    view(m, app.term.begin_frame());
    app.term.end_frame(h);
  }
  m.fft.destroy(h);
  app.close();
  return 0;
}
```

## How the program works

**`Model`** holds everything the program knows, in arrays of fixed size, so after `Fft::create` the pipeline allocates nothing. The model is about 40 KB, so `main` makes it `static` rather than a local variable on the stack.

**`synthesize`** stands in for a microphone. Each tone keeps a `phase`, its position in its cycle, and moves it forward a little for every sample. Keeping the phase is what lets a tone change frequency without a click: the tune steps and the siren glides, and each carries on from where it was.

**`step`** is the pipeline from the figure, top to bottom. The last two lines push the waterfall down one row and put the newest levels in row 0, because `draw_heatmap` draws its values row by row from the top.

**`update`** and **`view`** are the two halves of every `oat::tui` program: one changes the model when a message arrives, the other draws the model and changes nothing. A `Tick` message is what drives `step`. In `view`, `draw_spectrum` takes the levels and the peak marks, `draw_heatmap` takes the waterfall and its column count, and both are given the same whole number of columns per band so that a bar sits exactly above its trail.

**`main`** sets `tick_ns` to the time 2,048 samples take at 48 kHz, 42.7 milliseconds, so the display runs at the speed of the sound it shows.

## Run the analyzer

In the `analyzer` folder, build and run it:

```bash
cmake -S . -B build
cmake --build build
./build/analyzer
```

The sound has four parts:

| On screen | What it is | What it shows |
| --- | --- | --- |
| The wide hump on the left | One pure bass tone at 110 Hz. | Resolution. A bin is 23.4 Hz wide and the window spreads a tone over three or four of them, which down here is close to an octave. |
| Two narrow peaks that jump together | The tune and its overtone, at twice the frequency. | On a scale of octaves, a doubling is always the same distance: eight bars. |
| The wandering line on the right | A siren gliding between 2 and 8 kHz. | The waterfall's vertical axis is time, so a tone that changes frequency leaves a slanted trail. |
| Darkness everywhere else | A faint hiss, too quiet to reach the floor. | The floor passed to `to_levels` decides what counts as silence. |

Now press `w`. The program passes `Window::None` instead of `Window::Hann`, and every tone leaks across the whole display:

![The same terminal window with the window switched off. The spectrum is a ramp that fills the chart from left to right with the peaks barely standing out of it, and the waterfall is washed with colour from edge to edge.](../../images/guide/math-shot-analyzer-leak.svg "The same sound with `Window::None`. This is the leakage from the first chapter, live.")

Press `w` again to get the window back, the space bar to freeze the picture, and `q` to quit.

## Three things to try

1. **Sharpen the bass.** Change `N` to 8192. A bin is now 5.9 Hz and the hump becomes a peak. One transform now covers 171 ms of sound, however, so the tune's steps blur, and the siren smears because it moves while those samples are being taken.
2. **Move the floor.** Change the `-60` in `step` to `-40` and the skirts of the peaks disappear; change it to `-90` and the hiss rises out of the dark.
3. **Feed it something real.** Only `synthesize` makes the sound. Replace it with anything that fills `m.samples` with `f32` values: a file you read, or an audio device.

## When not to use it

A bar in this analyzer moves in steps of an eighth of a row, which is three quarters of a decibel when sixty decibels are spread over ten rows. For measurements, print the numbers as the first chapter did.

## In short

| Call | What it does |
| --- | --- |
| `log_bands(mags, rate, lo_hz, hi_hz, bands)` | Regroups the `n / 2` bins of a spectrum into `bands.size()` bands, equally wide in octaves. Each takes its largest bin. |
| `to_levels(bands, -60)` | Bands to 0..1 for drawing, with 60 dB of range. |
| `peak_hold(held, now, fall)` | Marks that drop by `fall` per call and are pushed back up by `now`. |
| `tui::draw_spectrum(buf, area, data)` | Bars from `levels`, marks from `peaks`. |
| `tui::draw_heatmap(buf, area, data)` | A grid of values as colours: with one row per tick, a waterfall. |
| `AppOptions.tick_ns` | How often a `Tick` message arrives. Match it to the time your samples cover. |

---

Next: [Shipping it](../7-shipping/README.md)
