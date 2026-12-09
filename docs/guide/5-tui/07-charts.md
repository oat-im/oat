# Charts

Turn arrays of numbers into bar charts, line charts, histograms, heatmaps and more, and pick the right chart for the data you have.

Charts are widgets for numbers, called the same way: fill in a struct and call `draw_`. They share a few conventions, and one program shows them all. The chapter assumes you have read [Widgets](05-widgets.md).

<!-- prelude
using namespace oat::tui;
-->

## The stand has numbers now

Your bubble tea stand at a weekend market has used `tea-stand` for some weeks, and the numbers pile up faster than you can read them. You want to know which hours are busy, which days sell the most, and how long people wait for a cup. A column of figures does not show that at a glance, so you want the program to draw charts.

You will get there in three steps:

1. One chart: the cups of one week as bars, with the conventions that every chart shares.
2. A program that holds the stand's numbers, made up to resemble the weeks you have had.
3. Eight charts of those numbers on two pages, and what each kind of chart is for.

## Step 1: a week of cups as bars

Start with the numbers you know best, the cups sold on each day of one week. Three lines draw them:

```cpp
Buffer frame = Buffer::create(40, 12, h);
const f32 cups[] = {31, 28, 35, 42, 58, 77, 64};
draw_bar_chart(frame, frame.area(), BarChartData{.values = cups});
```

Every chart follows the same conventions:

- **Values are `f32`, in a `Span`.** The chart looks at your array and copies nothing, so any array, `Array<f32>` or part of one will do.
- **NaN values are not drawn.** A value that is "not a number" is left out: a line breaks there, or a bar is missing. Use `NAN` from `<math.h>` for a measurement you do not have, instead of a 0 that would look like a real one.
- **A `Range` is the two ends of an axis.** `Range{0, 100}` fixes it. Leave it at its default, where both ends are equal, and the chart takes the range from the data.
- **A ramp is a list of colours.** Charts that colour by value take a `Span<const Color>` and spread it evenly from the lowest value to the highest, blending between RGB neighbours. Leave it empty to use the chart's own colours.
- **Nothing is allocated and nothing is kept**, as with every widget.

Charts draw finer than a cell. Bars end on an eighth of a cell, and lines are drawn in braille characters, which give every cell a grid of 2 by 4 dots.

## Step 2: the numbers to draw

You have more questions than one chart can answer, so this step starts a program that holds all the stand's numbers in one place. It makes the numbers up itself, and you can try every chart before you trust one with a real week. Three sets, a sound, a signal and a price of tea, are not numbers the stand keeps. The program includes them to show the charts made for those kinds of data.

This chapter's `src/main.cpp` replaces the one from the chapter before. The loop in `main` is the first chapter's loop, and the grid of panels uses `split` and `draw_block` from [Layout](04-layout.md) and [Widgets](05-widgets.md). The data and the charts are new. The menu, the sales, the mouse and the message list of earlier chapters are left out: this program only draws charts.

<details><summary>The build file</summary>

The build file is the one from the first chapter with one new line, `target_precompile_headers`, at the end.

```cmake file=tea-stand/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(tea-stand LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)   # nothing here needs the OS layer, or SDL3
set(OAT_BUILD_TUI ON)   # build oat::tui, which is off by default
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(tea-stand src/main.cpp)
oat_use(tea-stand tui LINT src)
target_precompile_headers(tea-stand PRIVATE <math.h>)
```

`<math.h>` is in the list of precompiled headers because the program calls `sinf`.

</details>

`src/main.cpp` is the five blocks that follow, in order. The first block holds the colours:

```cpp file=tea-stand/src/main.cpp
using namespace oat;
using namespace oat::tui;

static constexpr Color MATCHA = Color::rgb(75, 224, 138);
static constexpr Color TARO = Color::rgb(165, 139, 255);
static constexpr Color PEACH = Color::rgb(255, 95, 102);
static constexpr Color HONEY = Color::rgb(255, 166, 48);
static constexpr Color SKY = Color::rgb(69, 212, 240);
static constexpr Color GREY = Color::indexed(244);
```

All the numbers the charts show are in one struct:

```cpp file=tea-stand/src/main.cpp append
// Numbers to draw, made up once at the start.
struct Data {
  f32 week[7];    // cups sold on each weekday
  f32 queue[48];  // people waiting, every quarter of an hour
  f32 served[48]; // cups served in the same quarter
  f32 wave[512];  // a sound: samples from -1 to 1
  f32 levels[20]; // its loudness in 20 bands, 0 to 1
  f32 peaks[20];
  f32 busy[7 * 12]; // orders by weekday (rows) and hour (columns)
  f32 signal[640];  // a line that carries bits, 16 samples a bit
  f32 waits[400];   // minutes each customer waited
  Candle price[32]; // the price of tea, day by day
};
```

`make` invents the numbers. It has nothing to do with the terminal. Skim it:

```cpp file=tea-stand/src/main.cpp append
static void make(Data& d) {
  Rng rng = Rng::seeded(7);
  static constexpr f32 WEEK[7] = {31, 28, 35, 42, 58, 77, 64};
  for (u32 i = 0; i < 7; ++i) d.week[i] = WEEK[i];
  for (u32 i = 0; i < 48; ++i) {
    f32 rush = sinf(i * 0.131f) * sinf(i * 0.131f); // two busy spells
    d.queue[i] = 1 + 9 * rush + 2 * rng.next_f32();
    d.served[i] = 3 + 5 * rush + rng.next_f32();
  }
  d.queue[30] = d.queue[31] = NAN; // nobody counted: a gap in the line
  for (u32 i = 0; i < 512; ++i) d.wave[i] = sinf(i * 0.21f) * sinf(i * 0.0123f);
  for (u32 i = 0; i < 20; ++i) {
    d.levels[i] = 0.95f / (1 + i * 0.25f) + 0.1f * rng.next_f32();
    d.peaks[i] = min(1.0f, d.levels[i] + 0.12f);
  }
  for (u32 day = 0; day < 7; ++day)
    for (u32 hour = 0; hour < 12; ++hour) {
      f32 lunch = 1 / (1 + (hour - 2.5f) * (hour - 2.5f));
      f32 evening = 1 / (1 + (hour - 8.5f) * (hour - 8.5f) / 3);
      d.busy[day * 12 + hour] = WEEK[day] * (lunch + evening);
    }
  f32 v = 0;
  f32 target = 1;
  for (u32 i = 0; i < 640; ++i) {
    if (i % 16 == 0) target = rng.range(0, 2) ? 1.0f : -1.0f;
    v += (target - v) * 0.3f;
    d.signal[i] = v + 0.08f * (rng.next_f32() - 0.5f);
  }
  for (u32 i = 0; i < 400; ++i)
    d.waits[i] = 4 * (rng.next_f32() + rng.next_f32() + rng.next_f32());
  f32 p = 20;
  for (u32 i = 0; i < 32; ++i) {
    f32 open = p;
    p += 3 * (rng.next_f32() - 0.45f);
    d.price[i] = Candle{open, max(open, p) + rng.next_f32(),
                        min(open, p) - rng.next_f32(), p};
  }
}
```

## Step 3: eight charts on two pages

The program draws the numbers in eight ways on two pages, and Tab changes the page. The first page shows the week, the queue, the waiting times and the price of tea. The second page shows the sound, the signal and the busy hours of the week.

`panel` draws a titled box and returns the rectangle inside it. `view` splits the window into a grid of two by two and draws one chart per cell. Each chart's title is the name of the function that drew it:

```cpp file=tea-stand/src/main.cpp append
static Rect panel(Buffer& frame, Rect cell, Str title) {
  return draw_block(frame, cell,
                    BlockData{.title = title, .border_style = Style{.fg = GREY}});
}

void view(const Data& d, u32 page, Buffer& frame) {
  // A 2 x 2 grid.
  const Constraint half[] = {Constraint::fill(), Constraint::fill()};
  Rect row[2], c[4];
  split(frame.area(), Direction::Vertical, half, row);
  split(row[0], Direction::Horizontal, half, Span<Rect>(c, 2));
  split(row[1], Direction::Horizontal, half, Span<Rect>(c + 2, 2));

  if (page == 0) {
    static constexpr Str DAYS[] = {"Mon", "Tue", "Wed", "Thu",
                                   "Fri", "Sat", "Sun"};
    static constexpr Color WEEKEND[] = {MATCHA, MATCHA, MATCHA, MATCHA,
                                        MATCHA, HONEY,  HONEY};
    draw_bar_chart(
        frame, panel(frame, c[0], " draw_bar_chart: cups a day "),
        BarChartData{
            .values = d.week, .labels = DAYS, .colors = WEEKEND, .bar_width = 4});

    const Series lines[] = {
        {.y = d.queue, .name = "waiting", .color = PEACH},
        {.y = d.served, .name = "served", .color = SKY, .plot = Plot::Dots},
    };
    // draw_chart returns the area inside the axes, to draw more on top:
    // here a line at "8 people waiting". A cell is 2 dots wide and 4 high.
    Rect plot = draw_chart(
        frame, panel(frame, c[1], " draw_chart: the queue by the hour "),
        ChartData{.series = lines, .y = {0, 12}, .axis_style = Style{.fg = GREY}});
    i32 at = static_cast<i32>((1 - 8.0f / 12) * (plot.h * 4 - 1));
    plot_line(frame, plot, 0, at, plot.w * 2 - 1, at, Style{.fg = GREY});

    draw_histogram(frame, panel(frame, c[2], " draw_histogram: minutes waited "),
                   HistogramData{.samples = d.waits,
                                 .range = {0, 12},
                                 .bins = 24,
                                 .style = Style{.fg = TARO}});

    draw_candles(frame, panel(frame, c[3], " draw_candles: the price of tea "),
                 CandleData{.candles = d.price});
  } else {
    draw_waveform(frame, panel(frame, c[0], " draw_waveform: a sound "),
                  WaveformData{.samples = d.wave, .style = Style{.fg = MATCHA}});

    draw_spectrum(frame, panel(frame, c[1], " draw_spectrum: its bands "),
                  SpectrumData{.levels = d.levels,
                               .peaks = d.peaks,
                               .peak = Color::indexed(15)});

    static constexpr Color WARM[] = {
        Color::rgb(10, 14, 19), Color::rgb(11, 111, 140),
        Color::rgb(255, 166, 48), Color::rgb(255, 255, 255)};
    draw_heatmap(frame,
                 panel(frame, c[2], " draw_heatmap: orders by day and hour "),
                 HeatmapData{.values = d.busy, .columns = 12, .ramp = WARM});

    draw_eye(frame, panel(frame, c[3], " draw_eye: a signal, bit over bit "),
             EyeData{.samples = d.signal, .period = 16, .range = {-1.2f, 1.2f}});
  }
}
```

`main` is the loop. It handles Tab and `q` in place, because the page number is the only state:

```cpp file=tea-stand/src/main.cpp append
int main() {
  Allocator h = heap();
  Data data;
  make(data);

  Application app;
  if (!app.open({}, h)) return 1;
  u32 page = 0;
  Msg msg;
  while (app.wait()) {
    while (app.next(msg)) {
      if (msg.kind != MsgKind::Key) continue;
      if (msg.key.key == Key::Tab) page = 1 - page;
      if (msg.key.key == Key::Char && msg.key.codepoint == 'q') app.quit();
    }
    view(data, page, app.term.begin_frame());
    app.term.end_frame(h);
  }
  app.close();
  return 0;
}
```

![Four charts in a grid. A bar chart of cups sold on each weekday, with Saturday and Sunday in another colour. A line chart of the queue through the day with a gap in the line and a second series as dots. A histogram of waiting times that rises to a peak and falls again. A candlestick chart of a price that rises and falls.](../../images/guide/tui-charts-1.svg "Page one: a bar chart, a chart with two series, a histogram and candles.")

### Bars, lines, histograms and candles

**`draw_bar_chart`** is for a handful of amounts with names. `labels` go under the bars, `colors` repeats if it is shorter than `values`, and `numbers` (on by default) writes each value at the foot of its bar. `horizontal = true` turns the chart on its side, with labels on the left, which suits long names. Bars that do not fit in the width are left out, so check the arithmetic: seven bars of width 4 with a gap of 1 need 34 columns.

**`draw_chart`** plots one or more `Series` against shared axes. A series is its `y` values, a `name` for the legend, a `color`, and how to plot it: `Plot::Line`, `Plot::Dots` or `Plot::Area`. Without `x` values the points are spread evenly over the width; give `x` as well and you have a scatter plot. In the screenshot the `waiting` line breaks once: that is the pair of NaN values the program stores in `queue[30]` and `queue[31]`.

`draw_chart` returns the rectangle inside the axes, so that you can draw on top of it. The program adds a horizontal line at "8 people waiting" with `plot_line`, which joins two points given in dots, not cells: a plot area of `w` by `h` cells is `2 * w` dots wide and `4 * h` dots high, with (0, 0) at the top left. `plot_dot` sets a single dot.

**`draw_histogram`** counts how many samples fall into each of `bins` equal parts of `range` and draws the counts. Give it the raw samples, not the counts. Samples outside the range are ignored.

**`draw_candles`** draws one `Candle{open, high, low, close}` per column: a thin line from low to high and a solid body from open to close, coloured by whether the close was above the open. If there are more candles than columns, the newest are shown.

![Four more charts. A waveform of a sound that swells and fades twice. A spectrum of twenty bars that fall from left to right, green at the bottom and red at the top, with a small mark above each. A heatmap with two bright columns. An eye diagram: traces that cross over each other and leave two open gaps between them.](../../images/guide/tui-charts-2.svg "Page two: a waveform, a spectrum, a heatmap and an eye diagram.")

### Waveforms, spectra, heatmaps and eyes

**`draw_waveform`** squeezes all of its samples into the width, however many there are. A column that covers many samples is drawn from the lowest to the highest of them, the way an oscilloscope shows a signal. The range is -1 to 1 unless you say otherwise.

**`draw_spectrum`** draws one bar per band from `levels`, each from 0 to 1, coloured by height, with an optional mark from `peaks` held above each bar. The numbers come from somewhere else: [Signal math](../6-math/README.md) turns sound into bands, and its last chapter builds a spectrum analyzer from `oat::math` and `oat::tui`.

**`draw_heatmap`** shows a grid of values as colour. `values` is row after row, top row first, and `columns` says how long a row is. The grid is stretched over the rectangle, and each cell shows two values, one above the other, by drawing a half block with a different foreground and background. A grid with one row per moment in time is a spectrogram.

**`draw_eye`** cuts a signal that carries bits into stretches of `symbols` bit periods, 2 unless you say otherwise, and draws them on top of each other. Where the traces leave a clear hole, the "eye", the bits can be told apart. `period` is the number of samples per bit.

## What the stand has now

The program shows which days sell the most, how the queue grows and shrinks through the day, and which hours on which days are busy. Its screen is still only characters, and you want pictures on it that must also work on the old laptop's terminal, which has no graphics. [The next chapter](08-images.md) adds them.

## Choosing a chart

| You have | Draw it with |
| --- | --- |
| A few named amounts to compare | `draw_bar_chart` |
| A value that changes over time, or one value against another | `draw_chart`, `Plot::Line` |
| Separate measurements, not a continuous quantity | `draw_chart`, `Plot::Dots` |
| A trend that fits in one row of a table or a status line | `draw_sparkline` from [Widgets](05-widgets.md) |
| Thousands of samples of a signal | `draw_waveform` |
| How often each value occurs | `draw_histogram` |
| A value for every point of a grid, or of time and frequency | `draw_heatmap` |
| Loudness per frequency band, live | `draw_spectrum` |
| Open, high, low and close per period | `draw_candles` |

A terminal cell is roughly twice as tall as it is wide, so a chart that is 30 columns by 15 rows is about square on screen. Also, a chart needs room: under ten rows, a line chart shows little that a sparkline would not.

## Getting it wrong

Charts take `f32` and nothing else. An array of `double`, which is what a literal like `3.5` makes unless you write `3.5f`, does not convert:

```cpp fails
const f64 hours[] = {3.5, 4.0, 6.5};
Buffer frame = Buffer::create(40, 12, h);
draw_bar_chart(frame, frame.area(), BarChartData{.values = hours});
```

```console
error: could not convert 'hours' from 'const oat::f64 [3]' {aka 'const double [3]'}
to 'oat::Span<const float>' {aka 'std::span<const float, 18446744073709551615>'}
```

That is GCC's wording. Declare the array as `f32`, or keep the data as `f32` from the start.

The quieter mistakes are these:

- **A chart that is one flat line.** The cause is a `Range` that the data never comes near, such as -1 to 1 for values in the thousands. Leave the range out until the chart looks right, then fix it.
- **An axis that jumps about.** With no range, every frame takes it from the data, so a live chart rescales as values come and go. For anything that updates, fix the range.
- **A heatmap that looks shuffled.** `columns` does not match the row length the data was written with.

## When not to use a chart

When exact figures matter, a table of seven values is clearer than seven bars. Use a chart to show trends, outliers and comparisons.

## In short

| You write | It means |
| --- | --- |
| `Span<const f32>` values | Every chart reads your array in place. |
| `NAN` | A missing value: a gap, not a zero. |
| `Range{lo, hi}` | Fix an axis; leave it out to fit the data. |
| `draw_bar_chart`, `draw_histogram` | Named amounts; how samples are distributed. |
| `draw_chart` with `Series` | Lines, dots or areas on shared axes; returns the plot area. |
| `plot_line`, `plot_dot` | Your own marks, in dots: 2 per column, 4 per row. |
| `draw_waveform`, `draw_spectrum`, `draw_eye` | Signals: samples, bands, bits. |
| `draw_heatmap` | A grid of values as colour. |

---

Next: [Images and what the terminal can draw](08-images.md)
