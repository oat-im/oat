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

/// @header
/// This header declares charts drawn from arrays of numbers: bar charts, line charts, waveforms, spectra, heatmaps, eye diagrams, histograms and candlesticks. Each `draw_` function writes into a `Buffer`, clipped to the `Rect` that it is given, allocates no memory and keeps no state from one frame to the next.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/charts.h>`, or `<oat/tui.h>` for all of the terminal UI |
/// | Source | [`include/oat/tui/charts.h`](../../../include/oat/tui/charts.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Charts](../../guide/5-tui/07-charts.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Range`](charts/Range.md) | The values at the two ends of an axis. |
/// | [`BarChartData`](charts/BarChartData.md) | A bar chart: one bar per value. |
/// | [`Series`](charts/Series.md) | One set of points of a line chart. |
/// | [`ChartData`](charts/ChartData.md) | A line chart with axes and a legend. |
/// | [`WaveformData`](charts/WaveformData.md) | Samples drawn as an oscilloscope trace. |
/// | [`SpectrumData`](charts/SpectrumData.md) | A spectrum analyzer: one bar per band. |
/// | [`HeatmapData`](charts/HeatmapData.md) | A grid of values shown as colours. |
/// | [`EyeData`](charts/EyeData.md) | A signal cut into equal stretches and drawn on top of itself. |
/// | [`HistogramData`](charts/HistogramData.md) | How many samples fall in each part of a range. |
/// | [`Candle`](charts/Candle.md) | The open, high, low and close of one period. |
/// | [`CandleData`](charts/CandleData.md) | A candlestick chart. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`ramp_color`](charts/ramp_color.md) | Returns the colour at a point along a list of colours. |
/// | [`plot_dot`](charts/plot_dot.md) | Adds one braille dot to a cell. |
/// | [`plot_line`](charts/plot_line.md) | Draws a line of braille dots. |
/// | [`draw_bar_chart`](charts/draw_bar_chart.md) | Draws a bar chart. |
/// | [`draw_chart`](charts/draw_chart.md) | Draws a line chart and returns its plot area. |
/// | [`draw_waveform`](charts/draw_waveform.md) | Draws a waveform. |
/// | [`draw_spectrum`](charts/draw_spectrum.md) | Draws a spectrum. |
/// | [`draw_heatmap`](charts/draw_heatmap.md) | Draws a heatmap. |
/// | [`draw_eye`](charts/draw_eye.md) | Draws an eye diagram. |
/// | [`draw_histogram`](charts/draw_histogram.md) | Draws a histogram. |
/// | [`draw_candles`](charts/draw_candles.md) | Draws candlesticks. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`Plot`](charts/Plot.md) | How the points of a series are drawn: a line, dots or a filled area. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/widgets.h`](widgets.md) | Widgets, including `draw_sparkline` for a small chart of whole numbers. |
/// | [`oat/tui/buffer.h`](buffer.md) | `Buffer`, which charts draw into. |
/// | [`oat/tui/base.h`](base.md) | `Rect`, `Color` and `Style`. |
/// | [`oat/tui/layout.h`](layout.md) | `split`, which divides the screen into areas for charts. |

#include "buffer.h"

namespace oat::tui {

/// @page Range  tui::Range
/// A `Range` holds the values at the two ends of an axis of a chart. When `lo` equals `hi`, or when either end is not finite, the chart takes the range from its data instead: from the lowest finite value to the highest.
///
/// A range taken from the data is never zero wide. When the data has no finite value, the range is 0 to 1. When every finite value is the same value `v`, the range is `v - 1` to `v + 1`.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `f32 lo` | `0` | The value at the bottom or the left end. |
/// | `f32 hi` | `0` | The value at the top or the right end. |
///
/// ## Notes
///
/// Every chart takes its values as `f32`, and a NaN value is a gap. A chart leaves a NaN out, or, where it has to draw something for the value, treats it as the bottom of the range.
///
/// [`ChartData`](ChartData.md), [`WaveformData`](WaveformData.md), [`HeatmapData`](HeatmapData.md), [`EyeData`](EyeData.md), [`HistogramData`](HistogramData.md) and [`CandleData`](CandleData.md) each hold a `Range`. Only `WaveformData` has a default other than 0 to 0: its range is -1 to 1.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(20, 6, h);
/// const f32 temps[] = {12, 18, 15};
/// const Series line[] = {{.y = temps}};
///
/// draw_chart(buf, buf.area(), ChartData{.series = line});   // y from 12 to 18
/// OAT_ASSERT(buf.at(0, 0).str() == "1" && buf.at(1, 0).str() == "8");
///
/// draw_chart(buf, buf.area(), ChartData{.series = line, .y = Range{0, 25}});
/// OAT_ASSERT(buf.at(0, 0).str() == "2" && buf.at(1, 0).str() == "5");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`ChartData`](ChartData.md) | A line chart with a range for each axis. |
/// | [`draw_chart`](draw_chart.md) | Writes the ends of the ranges beside the axes. |
struct Range {
  f32 lo = 0;
  f32 hi = 0;
};

/// @page ramp_color  tui::ramp_color
/// Returns the colour at the point `t` along a ramp, whose colours are spread evenly from 0 to 1. Two neighbouring colours that are both RGB colours are blended. Any other pair steps from the first colour to the second halfway between them.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `ramp` | The colours, from the one at 0 to the one at 1. |
/// | `t` | The point along the ramp. A value below 0 or a NaN counts as 0, and a value above 1 counts as 1. |
///
/// ## Return value
///
/// The colour at `t`. An empty ramp gives the default colour, `Color{}`.
///
/// ## Notes
///
/// [`draw_spectrum`](draw_spectrum.md), [`draw_heatmap`](draw_heatmap.md) and [`draw_eye`](draw_eye.md) choose their colours with `ramp_color`.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// const Color fade[] = {Color::rgb(0, 0, 0), Color::rgb(200, 100, 0)};
/// OAT_ASSERT(ramp_color(fade, 0.5f) == Color::rgb(100, 50, 0));
/// OAT_ASSERT(ramp_color(fade, 2) == Color::rgb(200, 100, 0));
///
/// const Color steps[] = {Color::indexed(1), Color::indexed(2)};
/// OAT_ASSERT(ramp_color(steps, 0.4f) == Color::indexed(1));
/// OAT_ASSERT(ramp_color(steps, 0.6f) == Color::indexed(2));
///
/// OAT_ASSERT(ramp_color({}, 0.5f) == Color{});
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Color`](../base/Color.md) | The type of each colour. |
/// | [`HeatmapData`](HeatmapData.md) | A chart that colours its values from a ramp. |
Color ramp_color(Span<const Color> ramp, f32 t);

/// @page plot_dot  tui::plot_dot
/// Adds the braille dot (`x`, `y`) to the braille character that its cell already holds, and gives the cell the style `s`. A cell that holds anything other than braille starts again from no dots.
///
/// The dot grid of `area` has 2 dots across and 4 dots down in every cell, with dot (0, 0) at the top left of `area`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The buffer to draw into. |
/// | `area` | The cells whose dots are counted from (0, 0). |
/// | `x` | The column of the dot, from 0 to `area.w * 2 - 1`. |
/// | `y` | The row of the dot, from 0 to `area.h * 4 - 1`. |
/// | `s` | The style of the cell. When `s.bg` is the default colour, the cell keeps its own background. |
///
/// ## Notes
///
/// A dot outside `area` or outside the buffer is not drawn.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(4, 2, h);
/// Style cyan{.fg = Color::indexed(6)};
///
/// plot_dot(buf, buf.area(), 0, 0, cyan);   // the top left dot of cell (0, 0)
/// plot_dot(buf, buf.area(), 1, 3, cyan);   // the bottom right dot of the same cell
/// OAT_ASSERT(buf.at(0, 0).str() == "⢁");
///
/// plot_dot(buf, buf.area(), 8, 0, cyan);   // outside the area: nothing
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`plot_line`](plot_line.md) | Draws a line of dots. |
/// | [`draw_chart`](draw_chart.md) | Returns the plot area of a chart, to draw more dots on. |
void plot_dot(Buffer& buf, Rect area, i32 x, i32 y, Style s);
/// @page plot_line  tui::plot_line
/// Draws the braille dots of the line from dot (`x0`, `y0`) to dot (`x1`, `y1`), each as [`plot_dot`](plot_dot.md) draws it. The dot grid of `area` has 2 dots across and 4 dots down in every cell, with dot (0, 0) at the top left of `area`.
///
/// The ends of the line may lie outside `area`. Only the part of the line inside `area` is drawn.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The buffer to draw into. |
/// | `area` | The cells whose dots are counted from (0, 0). |
/// | `x0`, `y0` | The dot at one end. |
/// | `x1`, `y1` | The dot at the other end. |
/// | `s` | The style of every cell that the line passes through. When `s.bg` is the default colour, each cell keeps its own background. |
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(3, 2, h);
/// Style s{.fg = Color::indexed(3)};
///
/// plot_line(buf, buf.area(), 0, 0, 5, 0, s);       // the top row of dots
/// OAT_ASSERT(buf.at(0, 0).str() == "⠉" && buf.at(2, 0).str() == "⠉");
///
/// plot_line(buf, buf.area(), -10, 7, 100, 7, s);   // cut at both edges
/// OAT_ASSERT(buf.at(1, 1).str() == "⣀");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`plot_dot`](plot_dot.md) | Adds one dot. |
/// | [`draw_chart`](draw_chart.md) | Returns the plot area of a chart, to draw lines on. |
void plot_line(Buffer& buf, Rect area, i32 x0, i32 y0, i32 x1, i32 y1, Style s);

/// @page BarChartData  tui::BarChartData
/// `BarChartData` describes a bar chart for [`draw_bar_chart`](draw_bar_chart.md): one bar per value, upright side by side or lying one per row.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const f32> values` | `{}` | One value per bar. A negative value or a NaN draws no bar. |
/// | `Span<const Str> labels` | `{}` | One label per bar, or empty for no labels. |
/// | `Span<const Color> colors` | `{}` | The colours of the bars, used in turn and repeated. Empty uses `style.fg` for every bar. |
/// | `f32 max` | `0` | The value of a full bar. 0 means the largest value. |
/// | `u16 bar_width` | `3` | The width of an upright bar in columns. A bar that lies on its side is one row high. |
/// | `u16 gap` | `1` | The number of cells between two bars. |
/// | `bool numbers` | `true` | Shows each value: at the foot of an upright bar, or after a bar that lies on its side. |
/// | `bool horizontal` | `false` | With `true`, there is one bar per row, growing to the right, with the labels on the left. |
/// | `Style style` | `{}` | The style of the bars and of the whole area. |
/// | `Style label_style` | `{}` | The style of the labels. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_bar_chart`](draw_bar_chart.md) | Draws the bar chart. |
///
/// ## Notes
///
/// Bars are drawn to an eighth of a cell. A solid cell is a space in reverse video, not a full block glyph. Terminals fill a background from edge to edge, while a row of block glyphs shows thin gaps between them in terminals that draw those glyphs from the font.
///
/// A value above `max` draws a full bar. A `max` that is not above 0 means the largest value, and when no value is above 0, no bar is drawn.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(20, 3, h);
/// const f32 cups[] = {4, 2};
/// const Str names[] = {"tea", "milk"};
///
/// draw_bar_chart(buf, buf.area(), BarChartData{.values = cups, .labels = names, .horizontal = true});
/// OAT_ASSERT(buf.at(0, 0).str() == "t");    // the labels take the first 4 columns
/// OAT_ASSERT(buf.at(19, 0).str() == "4");   // the full bar, then its value
/// OAT_ASSERT(buf.at(11, 2).str() == "▌");   // the half bar ends in half a cell
/// OAT_ASSERT(buf.at(13, 2).str() == "2");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`draw_bar_chart`](draw_bar_chart.md) | Draws a `BarChartData`. |
/// | [`HistogramData`](HistogramData.md) | Bars that count samples instead of showing values. |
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

/// @page draw_bar_chart  tui::draw_bar_chart
/// Fills `area` with `chart.style` and draws the bars of `chart` that fit, starting from the first. Upright bars stand side by side with their labels on the row under them. With `chart.horizontal`, each bar lies on its own row and its label is on the left.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The buffer to draw into. |
/// | `area` | The cells to draw in. The part of `area` outside `buf` is left out. |
/// | `chart` | The values, labels and look of the chart. |
///
/// ## Notes
///
/// An upright bar is `chart.bar_width` columns wide, and a width of 0 counts as 1. When labels are given and `area` is more than one row high, the bottom row holds the labels, each cut to the width of its bar. The number of an upright bar is written on the bottom row of the bar, with as many decimals as fit in its width, up to two. A number that does not fit is left out. Where the bottom cell of the bar is solid, the number is in bold reverse video in the colours of the bar.
///
/// A bar that lies on its side is one row high, and `chart.gap` rows separate two bars. The labels take a column as wide as the widest of them, up to half of `area`. The number of each bar follows the bar, with up to two decimals, and room is kept for the widest number.
///
/// Numbers are whole when the value is whole, and have no decimals from 100 up.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(7, 4, h);
/// const f32 sales[] = {1, 2};
/// const Str days[] = {"a", "b"};
///
/// draw_bar_chart(buf, buf.area(), BarChartData{.values = sales, .labels = days});
/// OAT_ASSERT(buf.at(0, 0).str() == " ");    // the bar of 1 is half as high as the bar of 2
/// OAT_ASSERT(buf.at(0, 1).str() == "▄");
/// OAT_ASSERT(buf.at(1, 2).str() == "1");    // its number, on its foot
/// OAT_ASSERT(buf.at(4, 3).str() == "b");    // the label of the second bar
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`BarChartData`](BarChartData.md) | What the chart shows. |
/// | [`draw_histogram`](draw_histogram.md) | Draws bars that count samples. |
void draw_bar_chart(Buffer& buf, Rect area, const BarChartData& chart);

/// @page Plot  tui::Plot
/// `Plot` says how [`draw_chart`](draw_chart.md) draws the points of a [`Series`](Series.md).
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `Line` | Draws the points joined by lines. A NaN breaks the line. |
/// | `Dots` | Draws one braille dot per point. |
/// | `Area` | Draws the line and fills everything under it down to the bottom of the plot area. |
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(2, 1, h);
/// const f32 rise[] = {0, 1};
///
/// Series line[] = {{.y = rise, .plot = Plot::Line}};
/// draw_chart(buf, buf.area(), ChartData{.series = line, .axes = false});
/// OAT_ASSERT(buf.at(0, 0).str() == "⡠" && buf.at(1, 0).str() == "⠊");
///
/// line[0].plot = Plot::Area;
/// draw_chart(buf, buf.area(), ChartData{.series = line, .axes = false});
/// OAT_ASSERT(buf.at(0, 0).str() == "⣠" && buf.at(1, 0).str() == "⣾");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Series`](Series.md) | Holds a `Plot` for each set of points. |
enum class Plot : u8 { Line, Dots, Area };

/// @page Series  tui::Series
/// A `Series` is one set of points of a line chart, with the name and the colour that the points have in the legend. A [`ChartData`](ChartData.md) holds the series of a chart.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const f32> y` | `{}` | The y value of each point. |
/// | `Span<const f32> x` | `{}` | One x value for each y value, or empty to spread the points evenly over the width. |
/// | `Str name` | `{}` | The name shown in the legend. A series with an empty name is left out of the legend. |
/// | `Color color` | `Color{}` | The colour of the points, the line and the name. |
/// | `Plot plot` | `Plot::Line` | How the points are drawn, as a [`Plot`](Plot.md). |
///
/// ## Notes
///
/// When `x` and `y` differ in length, only the points that have both values are drawn. A point whose x or y value is not finite is left out, and the line breaks there.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(30, 8, h);
/// const f32 in[] = {3, 5, 4, 6};
/// const f32 out[] = {2, 2, 3, 1};
/// const Series both[] = {
///     {.y = in, .name = "in", .color = Color::indexed(2)},
///     {.y = out, .name = "out", .color = Color::indexed(1), .plot = Plot::Dots},
/// };
///
/// draw_chart(buf, buf.area(), ChartData{.series = both});
/// OAT_ASSERT(buf.at(27, 1).str() == "o");   // the legend, in the top right corner
/// OAT_ASSERT(buf.at(27, 1).fg == Color::indexed(1));
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`ChartData`](ChartData.md) | A line chart made of series. |
/// | [`Plot`](Plot.md) | How the points of a series are drawn. |
struct Series {
  Span<const f32> y;
  Span<const f32> x;   // one per y; empty spreads the points evenly over the width
  Str name;            // for the legend
  Color color;
  Plot plot = Plot::Line;
};

/// @page ChartData  tui::ChartData
/// `ChartData` describes a line chart for [`draw_chart`](draw_chart.md): one or more series drawn in braille dots, with axes and a legend.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const Series> series` | `{}` | The series, drawn in order. |
/// | `Range x` | `{}` | The range of the x axis, for the series that have x values. |
/// | `Range y` | `{}` | The range of the y axis. |
/// | `bool axes` | `true` | Draws the axis lines and the numbers at the ends of both ranges. |
/// | `bool legend` | `true` | Draws the names of the series in the top right corner. |
/// | `Style style` | `{}` | The style of the whole area. Its background is also the background of the points. |
/// | `Style axis_style` | `{}` | The style of the axis lines and their numbers. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_chart`](draw_chart.md) | Draws the chart and returns its plot area. |
///
/// ## Notes
///
/// When `x` or `y` is left at its default, its range is taken from the values of all the series, as [`Range`](Range.md) describes.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(20, 6, h);
/// const f32 load[] = {0.2f, 0.9f, 0.4f};
/// const Series cpu[] = {{.y = load, .name = "cpu"}};
///
/// Rect plot = draw_chart(buf, buf.area(), ChartData{.series = cpu, .axes = false, .legend = false});
/// OAT_ASSERT(plot == buf.area());           // without axes, the plot fills the area
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Series`](Series.md) | One set of points. |
/// | [`Range`](Range.md) | The range of each axis. |
struct ChartData {
  Span<const Series> series;
  Range x;             // for the series that have x values
  Range y;
  bool axes = true;    // axis lines, and the numbers at the ends of both ranges
  bool legend = true;  // the series' names in the top right corner
  Style style;
  Style axis_style;
};

/// @page draw_chart  tui::draw_chart
/// Fills `area` with `chart.style` and draws the line chart `chart`: its axes, its series in braille dots, and its legend. Returns the plot area inside the axes, so that the caller can draw more on top of the chart with [`plot_dot`](plot_dot.md) and [`plot_line`](plot_line.md).
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The buffer to draw into. |
/// | `area` | The cells to draw in. The part of `area` outside `buf` is left out. |
/// | `chart` | The series and the look of the chart. |
///
/// ## Return value
///
/// The plot area: `area` without the columns of the y axis and the rows of the x axis. Without axes, the plot area is all of `area`, cut to the buffer. An empty `Rect` when `area` and `buf` do not overlap.
///
/// ## Notes
///
/// The y axis is a line with the ends of the y range written to its left. The x axis is a line under the plot. The ends of the x range are written on the row under the x axis, and only when some series has finite x values. The axes are drawn only when `area` is at least 3 columns wider than the longest y number, and at least 3 rows high, or 4 with the x numbers. Numbers are whole when the value is whole, have up to two decimals otherwise, and have no decimals from 100 up.
///
/// The points of a series without x values are spread evenly over the width of the plot area. A point outside the range lies outside the plot area, and a line to that point is cut at the edge.
///
/// The legend is one row per named series, each with a dot in the colour of the series. The legend is left out when it does not fit in the plot area.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(20, 6, h);
/// const f32 when[] = {0, 10, 20};
/// const f32 temps[] = {12, 18, 15};
/// const Series line[] = {{.y = temps, .x = when}};
///
/// Rect plot = draw_chart(buf, buf.area(), ChartData{.series = line});
/// OAT_ASSERT(plot.x == 3 && plot.w == 17 && plot.h == 4);
/// OAT_ASSERT(buf.at(3, 5).str() == "0");    // the x range, under the x axis
/// OAT_ASSERT(buf.at(18, 5).str() == "2");
///
/// plot_line(buf, plot, 0, 0, plot.w * 2 - 1, 0, Style{.fg = Color::indexed(8)});
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`ChartData`](ChartData.md) | What the chart shows. |
/// | [`plot_line`](plot_line.md) | Draws on the plot area that `draw_chart` returns. |
/// | [`draw_waveform`](draw_waveform.md) | Draws many samples as one trace, without axes. |
Rect draw_chart(Buffer& buf, Rect area, const ChartData& chart);

/// @page WaveformData  tui::WaveformData
/// `WaveformData` describes a waveform for [`draw_waveform`](draw_waveform.md): every sample drawn across the width in braille dots, as on an oscilloscope.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const f32> samples` | `{}` | The samples, the oldest first. |
/// | `Range range` | `{-1, 1}` | The values at the bottom and the top of the area. A [`Range`](Range.md) with `lo` equal to `hi` is taken from the samples. |
/// | `Style style` | `{}` | The style of the trace and of the whole area. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_waveform`](draw_waveform.md) | Draws the waveform. |
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(4, 2, h);
/// const f32 flat[] = {2, 2};
///
/// draw_waveform(buf, buf.area(), WaveformData{.samples = flat});   // 2 is above -1 to 1
/// OAT_ASSERT(buf.at(0, 0).str() == "⠉");
///
/// draw_waveform(buf, buf.area(), WaveformData{.samples = flat, .range = Range{}});   // 1 to 3
/// OAT_ASSERT(buf.at(0, 0).str() == "⣀");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`draw_waveform`](draw_waveform.md) | Draws a `WaveformData`. |
/// | [`EyeData`](EyeData.md) | Samples cut into stretches and drawn on top of each other. |
struct WaveformData {
  Span<const f32> samples;
  Range range{-1, 1};
  Style style;
};

/// @page draw_waveform  tui::draw_waveform
/// Fills `area` with `wave.style` and draws all of `wave.samples` across the width of `area` in braille dots. With no more samples than dot columns, the samples are spread over the width and joined by lines. With more samples than dot columns, each column of dots covers several samples and is drawn from the lowest of them to the highest, joined to the column before it.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The buffer to draw into. |
/// | `area` | The cells to draw in. The part of `area` outside `buf` is left out. |
/// | `wave` | The samples and the look of the waveform. |
///
/// ## Notes
///
/// A sample outside the range is drawn at the nearer edge of `area`. A NaN or an infinite sample is left out. When there are no more samples than dot columns, a NaN breaks the trace.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(4, 2, h);   // 8 columns of dots
///
/// const f32 zero[8] = {};
/// draw_waveform(buf, buf.area(), WaveformData{.samples = zero});
/// OAT_ASSERT(buf.at(0, 0).str() == "⣀" && buf.at(3, 0).str() == "⣀");   // across the middle
/// OAT_ASSERT(buf.at(0, 1).str() == " ");
///
/// f32 buzz[16];
/// for (u32 i = 0; i < 16; ++i) buzz[i] = i % 2 ? 1.0f : -1.0f;
/// draw_waveform(buf, buf.area(), WaveformData{.samples = buzz});   // 2 samples per column
/// OAT_ASSERT(buf.at(0, 0).str() == "⣿" && buf.at(3, 1).str() == "⣿");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`WaveformData`](WaveformData.md) | What the waveform shows. |
/// | [`draw_chart`](draw_chart.md) | Draws a few points with axes and a legend. |
void draw_waveform(Buffer& buf, Rect area, const WaveformData& wave);

/// @page SpectrumData  tui::SpectrumData
/// `SpectrumData` describes a spectrum analyzer for [`draw_spectrum`](draw_spectrum.md): one bar per band, coloured by height, with an optional peak mark above each bar.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const f32> levels` | `{}` | One level per band, from 0 to 1. |
/// | `Span<const f32> peaks` | `{}` | One peak per band, from 0 to 1, or empty for no peak marks. A peak mark is held above its bar. |
/// | `u16 bar_width` | `0` | The number of columns per band. 0 fits the bands to the width. |
/// | `u16 gap` | `1` | The number of columns between two bars. |
/// | `Span<const Color> ramp` | `{}` | The colours from the bottom row to the top. Empty uses green, yellow and red. |
/// | `Color peak` | `Color{}` | The colour of the peak marks. |
/// | `Style style` | `{}` | The style of the whole area. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_spectrum`](draw_spectrum.md) | Draws the spectrum. |
///
/// ## Notes
///
/// A level or a peak below 0 or a NaN counts as 0, and one above 1 counts as 1.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(4, 4, h);
/// const f32 bass[] = {0.25f};
/// const Color ramp[] = {Color::indexed(2), Color::indexed(1)};
///
/// draw_spectrum(buf, buf.area(), SpectrumData{.levels = bass, .bar_width = 2, .ramp = ramp});
/// OAT_ASSERT(buf.at(1, 3).fg == Color::indexed(2));   // a quarter: the bottom row, 2 columns
/// OAT_ASSERT(buf.at(2, 3).str() == " " && buf.at(2, 3).attrs == 0);
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`draw_spectrum`](draw_spectrum.md) | Draws a `SpectrumData`. |
/// | [`BarChartData`](BarChartData.md) | Bars with labels and numbers. |
struct SpectrumData {
  Span<const f32> levels;  // one per band, 0 to 1
  Span<const f32> peaks;   // one per band, or empty: a mark held above each bar
  u16 bar_width = 0;       // columns per band; 0 fits the bands to the width
  u16 gap = 1;
  Span<const Color> ramp;  // from the bottom row to the top; empty is green, yellow, red
  Color peak;              // the colour of the peak marks
  Style style;
};

/// @page draw_spectrum  tui::draw_spectrum
/// Fills `area` with `spectrum.style` and draws one bar per band, to an eighth of a cell, starting from the first band. Each row of a bar takes its colour from the ramp, by the height of the row in `area`. A peak mark is a heavy line across the bar, drawn only in a cell that the bar has not reached.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The buffer to draw into. |
/// | `area` | The cells to draw in. The part of `area` outside `buf` is left out. |
/// | `spectrum` | The levels, the peaks and the look of the spectrum. |
///
/// ## Notes
///
/// With `spectrum.bar_width` 0, the bars are made as wide as they can be with `spectrum.gap` columns between them. When the bands do not fit with gaps, the gaps are dropped. When there are more bands than columns, each column shows the highest level and the highest peak of its bands. With a `bar_width` above 0, only the bands that fit are drawn.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(8, 4, h);   // two bars of 3 columns, a gap of 1
/// const f32 levels[] = {1, 0.5f};
/// const f32 peaks[] = {1, 0.75f};
///
/// draw_spectrum(buf, buf.area(), SpectrumData{.levels = levels, .peaks = peaks});
/// OAT_ASSERT(buf.at(0, 0).fg == Color::rgb(235, 80, 70));   // the top of a full bar is red
/// OAT_ASSERT(buf.at(4, 0).str() == " ");                    // the bar of 0.5 is 2 rows high
/// OAT_ASSERT(buf.at(4, 1).str() == "━");                    // with its peak in the row above
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`SpectrumData`](SpectrumData.md) | What the spectrum shows. |
/// | [`ramp_color`](ramp_color.md) | Chooses the colour of each row. |
/// | [`draw_histogram`](draw_histogram.md) | Draws bars that count samples. |
void draw_spectrum(Buffer& buf, Rect area, const SpectrumData& spectrum);

/// @page HeatmapData  tui::HeatmapData
/// `HeatmapData` describes a grid of values for [`draw_heatmap`](draw_heatmap.md), each value shown as a colour from a ramp.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const f32> values` | `{}` | The values, row by row, the top row first. |
/// | `u32 columns` | `0` | The number of values in each row. With 0, nothing is drawn. |
/// | `Range range` | `{}` | The values at the two ends of the ramp. The default takes the range from `values`, as [`Range`](Range.md) describes. |
/// | `Span<const Color> ramp` | `{}` | The colours from the lowest value to the highest. Empty uses a ramp from dark to bright. |
/// | `Style style` | `{}` | The style of the whole area, which shows where a value is NaN. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_heatmap`](draw_heatmap.md) | Draws the heatmap. |
///
/// ## Notes
///
/// The number of rows is the number of values divided by `columns`, rounded down. Values left over after the last whole row are not drawn.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(1, 1, h);
/// const f32 column[] = {NAN, 1};   // the top value is missing
///
/// draw_heatmap(buf, buf.area(), HeatmapData{.values = column, .columns = 1});
/// OAT_ASSERT(buf.at(0, 0).str() == "▄");   // only the lower half is coloured
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`draw_heatmap`](draw_heatmap.md) | Draws a `HeatmapData`. |
/// | [`ramp_color`](ramp_color.md) | Turns a value into a colour. |
struct HeatmapData {
  Span<const f32> values;  // row-major, the top row first
  u32 columns = 0;         // values per row
  Range range;
  Span<const Color> ramp;  // from the lowest value to the highest; empty is dark to bright
  Style style;             // where a value is NaN
};

/// @page draw_heatmap  tui::draw_heatmap
/// Fills `area` with `heat.style` and stretches the grid of `heat.values` over `area`, with two values per cell, one above the other. A cell whose two values have the same colour is a space in that background colour. A cell whose values differ is an upper half block in the colour of the upper value, over a background in the colour of the lower value. For a spectrogram, give one row per moment in time.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The buffer to draw into. |
/// | `area` | The cells to draw in. The part of `area` outside `buf` is left out. |
/// | `heat` | The values and the look of the heatmap. |
///
/// ## Notes
///
/// When the grid has more rows or columns than `area` can show, the values in between are skipped, not averaged. A NaN or an infinite value is not drawn: the half of the cell where it would be keeps the background of `heat.style`.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(2, 1, h);
/// const f32 grid[] = {0, 1,
///                     1, 0};
/// const Color dark_to_white[] = {Color::indexed(0), Color::indexed(15)};
///
/// draw_heatmap(buf, buf.area(), HeatmapData{.values = grid, .columns = 2, .ramp = dark_to_white});
/// const Cell& left = buf.at(0, 0);
/// OAT_ASSERT(left.str() == "▀");                // 0 above 1
/// OAT_ASSERT(left.fg == Color::indexed(0) && left.bg == Color::indexed(15));
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`HeatmapData`](HeatmapData.md) | What the heatmap shows. |
/// | [`ramp_color`](ramp_color.md) | Chooses the colour of each value. |
void draw_heatmap(Buffer& buf, Rect area, const HeatmapData& heat);

/// @page EyeData  tui::EyeData
/// `EyeData` describes an eye diagram for [`draw_eye`](draw_eye.md): a signal cut into stretches of a few symbol periods, which are drawn on top of each other.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const f32> samples` | `{}` | The samples of the signal. |
/// | `f32 period` | `0` | The number of samples per symbol. It need not be a whole number. |
/// | `f32 symbols` | `2` | The number of symbols across the width. |
/// | `Range range` | `{}` | The values at the bottom and the top of the area. The default takes the range from `samples`, as [`Range`](Range.md) describes. |
/// | `Span<const Color> ramp` | `{}` | The colours from cells that few traces cross to cells that many traces cross. Empty uses a ramp from blue to white. |
/// | `Style style` | `{}` | The style of the whole area. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_eye`](draw_eye.md) | Draws the eye diagram. |
///
/// ## Notes
///
/// Each stretch is `period * symbols` samples long. When that product is less than 2, [`draw_eye`](draw_eye.md) draws only the background.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(4, 1, h);
/// const f32 signal[] = {0, 1, 0, -1, 0, 1, 0, -1};
///
/// draw_eye(buf, buf.area(), EyeData{.samples = signal, .period = 0.5f});   // a stretch of 1 sample
/// OAT_ASSERT(buf.at(0, 0).str() == " ");
///
/// draw_eye(buf, buf.area(), EyeData{.samples = signal, .period = 2});      // a stretch of 4 samples
/// OAT_ASSERT(buf.at(0, 0).str() != " ");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`draw_eye`](draw_eye.md) | Draws an `EyeData`. |
/// | [`WaveformData`](WaveformData.md) | The same samples drawn once across the width. |
struct EyeData {
  Span<const f32> samples;
  f32 period = 0;          // samples per symbol; it need not be a whole number
  f32 symbols = 2;         // symbols across the width
  Range range;
  Span<const Color> ramp;  // from cells few traces cross to cells many do; empty is blue to white
  Style style;
};

/// @page draw_eye  tui::draw_eye
/// Fills `area` with `eye.style`, cuts `eye.samples` into stretches of `eye.symbols` periods, and draws the stretches on top of each other in braille dots. The more often the traces pass through a cell, the further up the ramp the colour of the cell is. A trace that leaves `area` on the right comes back in on the left.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The buffer to draw into. |
/// | `area` | The cells to draw in. The part of `area` outside `buf` is left out. |
/// | `eye` | The signal and the look of the eye diagram. |
///
/// ## Notes
///
/// `draw_eye` draws only the background when `eye.period * eye.symbols` is less than 2.
///
/// While it draws, `draw_eye` counts the dots added to each cell in [`Cell::reserved`](../buffer/Cell.md), up to 255. It sets every count back to 0 before it returns.
///
/// A NaN or an infinite sample is left out, and the trace breaks there.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(4, 1, h);   // 8 columns of dots
/// const f32 quiet[16] = {};               // two stretches of 8 samples, both flat
/// const Color ramp[] = {Color::indexed(4), Color::indexed(15)};
///
/// draw_eye(buf, buf.area(), EyeData{.samples = quiet, .period = 4, .ramp = ramp});
/// OAT_ASSERT(buf.at(0, 0).str() == "⠒");
/// OAT_ASSERT(buf.at(0, 0).fg == Color::indexed(15));   // every cell is crossed equally often
/// OAT_ASSERT(buf.at(0, 0).reserved == 0);
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`EyeData`](EyeData.md) | What the eye diagram shows. |
/// | [`draw_waveform`](draw_waveform.md) | Draws the signal once across the width. |
void draw_eye(Buffer& buf, Rect area, const EyeData& eye);

/// @page HistogramData  tui::HistogramData
/// `HistogramData` describes a histogram for [`draw_histogram`](draw_histogram.md): how many samples fall in each of a number of equal parts of a range.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const f32> samples` | `{}` | The samples to count. |
/// | `Range range` | `{}` | The range to divide. Samples outside it are not counted. The default takes the range from `samples`, as [`Range`](Range.md) describes. |
/// | `u16 bins` | `0` | The number of equal parts. 0 gives one per column. The number used is at most 512 and at most the width of the area. |
/// | `Style style` | `{}` | The style of the bars and of the whole area. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_histogram`](draw_histogram.md) | Draws the histogram. |
///
/// ## Notes
///
/// A NaN sample is not counted. A sample equal to the top of the range is counted in the last part.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(2, 2, h);
/// const f32 waits[] = {1, 6, 7, 20};   // 20 is outside 0 to 10
///
/// draw_histogram(buf, buf.area(), HistogramData{.samples = waits, .range = Range{0, 10}, .bins = 2});
/// OAT_ASSERT((buf.at(0, 0).attrs & attr::Reverse) == 0);   // 1 sample in 0 to 5: half the height
/// OAT_ASSERT((buf.at(1, 0).attrs & attr::Reverse) != 0);   // 2 samples in 5 to 10: the full height
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`draw_histogram`](draw_histogram.md) | Draws a `HistogramData`. |
/// | [`BarChartData`](BarChartData.md) | Bars for values that are already counted. |
struct HistogramData {
  Span<const f32> samples;
  Range range;             // samples outside it are not counted
  u16 bins = 0;            // 0 is one per column; at most 512, and at most the columns there are
  Style style;
};

/// @page draw_histogram  tui::draw_histogram
/// Fills `area` with `hist.style`, counts how many of `hist.samples` fall in each of the equal parts of `hist.range`, and draws one bar per part, to an eighth of a cell. The bars are scaled so that the part with the most samples fills the height of `area`. The parts share the width of `area` between them.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The buffer to draw into. |
/// | `area` | The cells to draw in. The part of `area` outside `buf` is left out. |
/// | `hist` | The samples and the look of the histogram. |
///
/// ## Notes
///
/// The number of parts is `hist.bins`, or the width of `area` when `hist.bins` is 0, and never more than the width of `area` or 512. When no sample falls in the range, only the background is drawn.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(3, 3, h);
/// const f32 rolls[] = {1, 2, 2, 3, 3, 3};
///
/// draw_histogram(buf, buf.area(), HistogramData{.samples = rolls, .bins = 3});   // 1, 2 and 3 samples
/// OAT_ASSERT((buf.at(0, 2).attrs & attr::Reverse) != 0);   // one row high
/// OAT_ASSERT((buf.at(0, 1).attrs & attr::Reverse) == 0);
/// OAT_ASSERT((buf.at(2, 0).attrs & attr::Reverse) != 0);   // three rows high
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`HistogramData`](HistogramData.md) | What the histogram counts. |
/// | [`draw_bar_chart`](draw_bar_chart.md) | Draws bars for values that are already counted. |
void draw_histogram(Buffer& buf, Rect area, const HistogramData& hist);

/// @page Candle  tui::Candle
/// A `Candle` holds the values of one period of a candlestick chart. A [`CandleData`](CandleData.md) holds the candles of a chart.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `f32 open` | `0` | The first value of the period. |
/// | `f32 high` | `0` | The highest value of the period. |
/// | `f32 low` | `0` | The lowest value of the period. |
/// | `f32 close` | `0` | The last value of the period. |
///
/// ## Notes
///
/// A candle whose close equals its open is drawn in the colour of a rising candle. [`draw_candles`](draw_candles.md) leaves out a candle with a value that is not finite.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(1, 1, h);
/// const Candle still[] = {{.open = 1, .high = 1, .low = 1, .close = 1}};
///
/// draw_candles(buf, buf.area(), CandleData{.candles = still});
/// OAT_ASSERT(buf.at(0, 0).fg == Color::indexed(2));   // the colour of a rising candle
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`CandleData`](CandleData.md) | A chart of candles. |
struct Candle {
  f32 open = 0;
  f32 high = 0;
  f32 low = 0;
  f32 close = 0;
};

/// @page CandleData  tui::CandleData
/// `CandleData` describes a candlestick chart for [`draw_candles`](draw_candles.md): one candle per column.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const Candle> candles` | `{}` | The candles, the oldest first. The newest candles that fit are shown. |
/// | `Range range` | `{}` | The values at the bottom and the top. When `lo` equals `hi`, the range is taken from the lows and highs of the candles shown. |
/// | `Color up` | `Color::indexed(2)` | The colour of a candle whose close is at or above its open. |
/// | `Color down` | `Color::indexed(1)` | The colour of a candle whose close is below its open. |
/// | `Style style` | `{}` | The style of the whole area. Its background is also the background of the candles. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_candles`](draw_candles.md) | Draws the candlestick chart. |
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(2, 1, h);   // room for 2 of the 3 candles
/// const Candle days[] = {
///     {.open = 1, .high = 2, .low = 1, .close = 2},
///     {.open = 2, .high = 2, .low = 1, .close = 1},
///     {.open = 1, .high = 2, .low = 1, .close = 2},
/// };
///
/// draw_candles(buf, buf.area(), CandleData{.candles = days});
/// OAT_ASSERT(buf.at(0, 0).fg == Color::indexed(1));   // the second candle, which falls
/// OAT_ASSERT(buf.at(1, 0).fg == Color::indexed(2));   // the third, which rises
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Candle`](Candle.md) | One candle. |
/// | [`draw_candles`](draw_candles.md) | Draws a `CandleData`. |
struct CandleData {
  Span<const Candle> candles; // oldest first; the newest that fit are shown
  Range range;                // lo == hi takes it from the candles shown
  Color up = Color::indexed(2);   // close at or above open
  Color down = Color::indexed(1);
  Style style;
};

/// @page draw_candles  tui::draw_candles
/// Fills `area` with `data.style` and draws one candle per column, to half a cell: a thin wick from the low to the high, and a solid body from the open to the close. When there are more candles than columns, the newest candles are shown.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The buffer to draw into. |
/// | `area` | The cells to draw in. The part of `area` outside `buf` is left out. |
/// | `data` | The candles and the look of the chart. |
///
/// ## Notes
///
/// A candle with a value that is not finite is left out, and its values do not count towards a range taken from the data. A solid cell of a body is a space in reverse video.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(2, 2, h);   // 4 half cells from 0 to 4
/// const Candle week[] = {
///     {.open = 1, .high = 4, .low = 0, .close = 3},
///     {.open = 3, .high = 3, .low = 1, .close = 2},
/// };
///
/// draw_candles(buf, buf.area(), CandleData{.candles = week});
/// OAT_ASSERT(buf.at(0, 1).str() == "▀");              // the foot of the first body
/// OAT_ASSERT(buf.at(1, 1).str() == "╵");              // the wick under the second body
/// OAT_ASSERT(buf.at(1, 0).fg == Color::indexed(1));   // the second candle falls
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`CandleData`](CandleData.md) | What the chart shows. |
/// | [`Candle`](Candle.md) | One candle. |
void draw_candles(Buffer& buf, Rect area, const CandleData& data);

} // namespace oat::tui
