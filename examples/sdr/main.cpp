// oat_sdr - a software-radio receiver display. Synthesized IQ samples go
// through oat::math's FFT into a spectrum and a waterfall; the symbols of one
// signal are drawn as a constellation and an eye diagram. q or Esc quits.
#include "console.h"

#include <oat/math.h>
#include <oat/oat.h>
#include <oat/tui.h>

#include <cmath>
#include <cstdlib>
#include <cstring>

using namespace oat;
using namespace oat::tui;
using namespace oat::math;

static constexpr u32 N = 2048, BINS = 256, HISTORY = 120, SYMBOLS = 600, EYE = 2048;
static constexpr f32 RATE = 2.4e6f, TAU = 6.2831853f, TICKS_PER_SECOND = 30;
static constexpr Color DIM = Color::rgb(110, 110, 120), CYAN = Color::rgb(80, 200, 230),
                       AMBER = Color::rgb(240, 190, 80), GREEN = Color::rgb(90, 210, 130);

struct Model {
  bool quit = false;
  u32 ticks = 0;
  Fft fft;
  Rng rng = Rng::seeded(11);
  f32 phase[4] = {};
  Complex iq[N], work[N];
  f32 mags[N], levels[BINS] = {}, peaks[BINS] = {}, waterfall[HISTORY * BINS] = {};
  f32 symbol_i[SYMBOLS], symbol_q[SYMBOLS], eye[EYE];
};

static Style fg(Color c) { return Style{c, Color{}, 0}; }
static f32 noise(Model& m) { return m.rng.next_f32() + m.rng.next_f32() + m.rng.next_f32() - 1.5f; }
static f32 bit(Model& m) { return (m.rng.next_u64() & 1) ? 1.0f : -1.0f; }
static Complex turn(f32 radians) { return Complex(std::cos(radians), std::sin(radians)); }
static f32 seconds(const Model& m) { return static_cast<f32>(m.ticks) / TICKS_PER_SECOND; }
static bool sending(const Model& m) { return std::fmod(seconds(m), 1.7f) < 0.9f; }

static void step(Model& m) {
  f32 t = seconds(m);
  bool burst = sending(m);
  f32 sweep = 1.0e6f * std::sin(t * 0.45f);
  Complex data(1, 0), shaped(0, 0);
  for (u32 i = 0; i < N; ++i) {
    f32 at = static_cast<f32>(i);
    Complex v(0.004f * noise(m), 0.004f * noise(m));
    // A broadcast station: a carrier whose frequency follows the programme.
    m.phase[0] += TAU * (-700e3f + 60e3f * std::sin(t * 9 + at * 0.004f) + 30e3f * std::sin(at * 0.05f)) / RATE;
    v += 0.5f * turn(m.phase[0]);
    m.phase[1] += TAU * 250e3f / RATE;
    v += 0.12f * turn(m.phase[1]);
    // Packets of QPSK, sixteen samples to a symbol, through a low-pass filter.
    if (i % 16 == 0) data = Complex(bit(m), bit(m));
    shaped += (data - shaped) * 0.2f;
    m.phase[2] += TAU * 620e3f / RATE;
    if (burst) v += 0.07f * shaped * turn(m.phase[2]);
    m.phase[3] += TAU * sweep / RATE;
    v += 0.09f * turn(m.phase[3]);
    m.iq[i] = v;
  }

  spectrum_iq(m.fft, m.iq, Window::Blackman, m.work, m.mags);
  f32 now[BINS];
  for (u32 b = 0; b < BINS; ++b) {
    f32 top = 0;
    for (u32 k = 0; k < N / BINS; ++k) top = max(top, m.mags[b * (N / BINS) + k]);
    now[b] = top * 4;
  }
  to_levels(now, -62);
  for (u32 b = 0; b < BINS; ++b) m.levels[b] += (now[b] - m.levels[b]) * 0.5f;
  peak_hold(m.peaks, m.levels, 0.01f);
  std::memmove(m.waterfall + BINS, m.waterfall, sizeof(f32) * BINS * (HISTORY - 1));
  std::memcpy(m.waterfall, now, sizeof(now));

  // What a receiver locked to the packets would recover: four points, a
  // little noise, and a slow rotation from the carrier it has not quite found.
  Complex drift = turn(0.06f * std::sin(t * 0.8f));
  for (u32 i = 0; i < SYMBOLS; ++i) {
    Complex s = Complex(0.7f * bit(m), 0.7f * bit(m)) * drift + Complex(0.09f * noise(m), 0.09f * noise(m));
    m.symbol_i[i] = s.real();
    m.symbol_q[i] = s.imag();
  }
  f32 level = -1, target = -1;
  for (u32 i = 0; i < EYE; ++i) {
    if (i % 16 == 0) target = bit(m);
    level += (target - level) * 0.3f;
    m.eye[i] = level + 0.06f * noise(m);
  }
  ++m.ticks;
}

static void update(Model& m, const Msg& msg) {
  if (msg.kind == MsgKind::Tick) step(m);
  if (msg.kind != MsgKind::Key) return;
  bool ctrl_c = msg.key.key == Key::Char && msg.key.codepoint == 'c' && (msg.key.mods & mod::Ctrl);
  if (msg.key.key == Key::Esc || ctrl_c || (msg.key.key == Key::Char && msg.key.codepoint == 'q')) m.quit = true;
}

static Rect panel(Buffer& f, Rect area, Str title) {
  BlockData b;
  b.title = title;
  b.type = BorderType::Rounded;
  b.border_style = fg(DIM);
  b.title_style = Style{Color{}, Color{}, attr::Bold};
  return draw_block(f, area, b);
}

static void view(const Model& m, Buffer& f) {
  Constraint outer[] = {Constraint::fixed(1), Constraint::fill()};
  Rect rows[2];
  split(f.area(), Direction::Vertical, outer, rows);
  f.put(rows[0].x, rows[0].y, " oat_sdr   100.000 MHz \xc2\xb7 2.4 Msps \xc2\xb7 2048-point FFT", Style{AMBER, Color{}, attr::Bold});

  Constraint columns[] = {Constraint::fill(), Constraint::fixed(46)};
  Rect main[2];
  split(rows[1], Direction::Horizontal, columns, main);

  Constraint left[] = {Constraint::fill(2), Constraint::fill(3)};
  Rect l[2];
  split(main[0], Direction::Vertical, left, l);
  static const Color RAMP[] = {Color::rgb(40, 120, 160), Color::rgb(80, 200, 230), Color::rgb(240, 220, 110),
                               Color::rgb(245, 120, 90)};
  SpectrumData spec;
  spec.levels = m.levels;
  spec.peaks = m.peaks;
  spec.gap = 0;
  spec.ramp = RAMP;
  spec.peak = Color::rgb(230, 230, 240);
  draw_spectrum(f, panel(f, l[0], " Spectrum \xc2\xb7 98.8 to 101.2 MHz "), spec);
  HeatmapData fall;
  fall.values = m.waterfall;
  fall.columns = BINS;
  fall.range = Range{0, 1};
  draw_heatmap(f, panel(f, l[1], " Waterfall "), fall);

  Constraint right[] = {Constraint::fill(5), Constraint::fill(4), Constraint::fixed(7)};
  Rect r[3];
  split(main[1], Direction::Vertical, right, r);

  // A constellation is a dot chart: in-phase across, quadrature up.
  Series points;
  points.x = m.symbol_i;
  points.y = m.symbol_q;
  points.color = CYAN;
  points.plot = Plot::Dots;
  ChartData constellation;
  constellation.series = Span<const Series>(&points, 1);
  constellation.x = Range{-1.2f, 1.2f};
  constellation.y = Range{-1.2f, 1.2f};
  constellation.axes = false;
  constellation.legend = false;
  draw_chart(f, panel(f, r[0], " Constellation \xc2\xb7 QPSK "), constellation);

  EyeData eye;
  eye.samples = m.eye;
  eye.period = 16;
  eye.range = Range{-1.3f, 1.3f};
  draw_eye(f, panel(f, r[1], " Eye diagram "), eye);

  static const Constraint WIDTHS[] = {Constraint::fixed(12), Constraint::fixed(8), Constraint::fill()};
  static const Str HEADER[] = {"MHz", "dB", "signal"};
  bool burst = sending(m);
  const Str cells[] = {" 99.300", "-6",  "broadcast FM", "100.250", "-18", "carrier", "100.620", burst ? "-23" : "",
                       burst ? "QPSK packets" : "QPSK, idle", "sweep", "-21", "chirp"};
  TableData table;
  table.widths = WIDTHS;
  table.header = HEADER;
  table.cells = cells;
  table.header_style = Style{GREEN, Color{}, attr::Bold};
  draw_table(f, panel(f, r[2], " Signals "), table);
}

static bool g_entered = false;
static void sink(void*, Span<const u8> bytes) { console_write(bytes); }
static void restore() {
  if (g_entered) leave(sink, nullptr, false);
  g_entered = false;
  console_close();
}

int main() {
  if (!console_open()) return 1;
  Allocator a = heap();
  static Model m;
  m.fft = Fft::create(N, a);
  for (u32 i = 0; i < HISTORY; ++i) step(m);

  enter(sink, nullptr, false);
  g_entered = true;
  std::atexit(restore);

  const u64 tick_ns = 1'000'000'000 / static_cast<u64>(TICKS_PER_SECOND);
  ConsoleSize size = console_size();
  u64 now = console_now_ns();
  char term_name[64], colorterm[64];
  DetectHints hints;
  hints.term = console_env("TERM", Span<char>(term_name, sizeof(term_name)));
  hints.colorterm = console_env("COLORTERM", Span<char>(colorterm, sizeof(colorterm)));
  Detect detect = Detect::begin(hints, now, sink, nullptr);
  Terminal term = Terminal::create(size.cols, size.rows, Caps{}, sink, nullptr, a);
  Input input;
  bool detected = false;
  u64 next_tick = now + tick_ns;
  u8 buf[4096];

  auto drain = [&] {
    Msg msg;
    while (input.next(msg))
      if (!detect.on_msg(msg, now)) update(m, msg);
  };
  while (!m.quit) {
    now = console_now_ns();
    ConsoleEvent ev = console_wait(Span<u8>(buf, sizeof(buf)), next_tick > now ? next_tick - now : 0);
    now = console_now_ns();
    if (ev.quit) break;
    if (ev.len) {
      input.feed(Span<const u8>(buf, ev.len), now);
      drain();
    }
    input.flush(now);
    drain();
    if (ev.resized) {
      size = console_size();
      term.resize(size.cols, size.rows, a);
    }
    if (now >= next_tick) {
      next_tick = max(next_tick + tick_ns, now);
      update(m, Msg::make_tick(now));
    }
    if (!detected && detect.poll(now)) {
      detected = true;
      term.set_caps(detect.caps);
    }
    view(m, term.begin_frame());
    term.end_frame(a);
  }
  term.destroy(a);
  m.fft.destroy(a);
  restore();
  console_exit_by_signal();
  return 0;
}
