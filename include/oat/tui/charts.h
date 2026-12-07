// oat/tui/charts.h - charts drawn from numbers.
//
// Like the widgets, each draw_* writes into a Buffer, clipped to its Rect,
// allocates nothing and keeps no state. Values are f32, and a NaN is a gap:
// it is left out, or counts as the bottom of the range where something has to
// be drawn. Bars are drawn to an eighth of a cell; lines and traces in
// braille, which gives every cell 2 x 4 dots.
//
// A solid cell is a reversed space, not a full block glyph: terminals fill a
// background from edge to edge, while a row of block glyphs shows seams in
// the ones that draw blocks from the font.
#pragma once

#include "buffer.h"

namespace oat::tui {

// The values at the two ends of an axis. lo == hi takes them from the data.
struct Range {
  f32 lo = 0;
  f32 hi = 0;
};

// The colour at t (0 to 1) of a ramp, whose colours are spread evenly from 0
// to 1. RGB neighbours blend; any other pair steps from one to the next. An
// empty ramp gives the default colour.
Color ramp_color(Span<const Color> ramp, f32 t);

// The dot grid of `area` has 2 dots per column and 4 per row, (0, 0) at the
// top left. plot_dot adds one dot to whatever braille its cell already holds
// and gives the cell s, keeping the cell's background if s has none.
// plot_line joins two dots, which may lie outside the area.
void plot_dot(Buffer& buf, Rect area, i32 x, i32 y, Style s);
void plot_line(Buffer& buf, Rect area, i32 x0, i32 y0, i32 x1, i32 y1, Style s);

struct BarChartData {
  Span<const f32> values;   // negative values and NaN draw no bar
  Span<const Str> labels;   // one per bar; empty for none
  Span<const Color> colors; // one per bar, repeating; empty uses style.fg
  f32 max = 0;              // the value of a full bar; 0 means the largest value
  u16 bar_width = 3;        // columns of a bar; a horizontal bar is one row
  u16 gap = 1;              // cells between bars
  bool numbers = true;      // each value, at the foot of its bar or after it
  bool horizontal = false;  // one bar per row growing right, labels on the left
  Style style;
  Style label_style;
};

// The bars that fit, from the first. Vertical bars have their labels on the
// row under them.
void draw_bar_chart(Buffer& buf, Rect area, const BarChartData& chart);

enum class Plot : u8 { Line, Dots, Area };

struct Series {
  Span<const f32> y;
  Span<const f32> x;   // one per y; empty spreads the points evenly over the width
  Str name;            // for the legend
  Color color;
  Plot plot = Plot::Line;
};

struct ChartData {
  Span<const Series> series;
  Range x;             // for the series that have x values
  Range y;
  bool axes = true;    // axis lines, and the numbers at the ends of both ranges
  bool legend = true;  // the series' names in the top right corner
  Style style;
  Style axis_style;
};

// Returns the plot area inside the axes, for drawing more on top of it.
Rect draw_chart(Buffer& buf, Rect area, const ChartData& chart);

struct WaveformData {
  Span<const f32> samples;
  Range range{-1, 1};
  Style style;
};

// All of `samples` across the width, like an oscilloscope: a dot column that
// covers several samples is drawn from the lowest to the highest of them.
void draw_waveform(Buffer& buf, Rect area, const WaveformData& wave);

struct SpectrumData {
  Span<const f32> levels;  // one per band, 0 to 1
  Span<const f32> peaks;   // one per band, or empty: a mark held above each bar
  u16 bar_width = 0;       // columns per band; 0 fits the bands to the width
  u16 gap = 1;
  Span<const Color> ramp;  // from the bottom row to the top; empty is green, yellow, red
  Color peak;              // the colour of the peak marks
  Style style;
};

// A spectrum analyzer: one bar per band, coloured by height. With bar_width
// 0 and more bands than columns, each column shows the highest of its bands.
void draw_spectrum(Buffer& buf, Rect area, const SpectrumData& spectrum);

struct HeatmapData {
  Span<const f32> values;  // row-major, the top row first
  u32 columns = 0;         // values per row
  Range range;
  Span<const Color> ramp;  // from the lowest value to the highest; empty is dark to bright
  Style style;             // where a value is NaN
};

// The grid stretched over the area with two values per cell vertically, in
// half blocks. A spectrogram is a heatmap with one row per moment.
void draw_heatmap(Buffer& buf, Rect area, const HeatmapData& heat);

struct EyeData {
  Span<const f32> samples;
  f32 period = 0;          // samples per symbol; it need not be a whole number
  f32 symbols = 2;         // symbols across the width
  Range range;
  Span<const Color> ramp;  // from cells few traces cross to cells many do; empty is blue to white
  Style style;
};

// An eye diagram: the signal cut into stretches of `symbols` periods, drawn
// on top of each other. Where more traces pass, the colour is further up the ramp.
void draw_eye(Buffer& buf, Rect area, const EyeData& eye);

struct HistogramData {
  Span<const f32> samples;
  Range range;             // samples outside it are not counted
  u16 bins = 0;            // 0 is one per column; at most 512
  Style style;
};

// How often the samples fall in each of `bins` equal parts of the range.
void draw_histogram(Buffer& buf, Rect area, const HistogramData& hist);

struct Candle {
  f32 open = 0;
  f32 high = 0;
  f32 low = 0;
  f32 close = 0;
};

struct CandleData {
  Span<const Candle> candles; // oldest first; the newest that fit are shown
  Range range;                // lo == hi takes it from the candles shown
  Color up = Color::indexed(2);   // close above open
  Color down = Color::indexed(1);
  Style style;
};

// One candle per column, to half a cell: a thin wick from low to high and a
// solid body from open to close.
void draw_candles(Buffer& buf, Rect area, const CandleData& data);

} // namespace oat::tui
