// app.cpp - Application: console bytes become messages, and the terminal is
// put back on every way out.

#include <oat/tui/app.h>
#include <oat/tui/console.h>

#include <cstdio>
#include <cstdlib>

namespace oat::tui {

static Application* g_app = nullptr;

static void console_sink(void*, Span<const u8> bytes) { console::write(bytes); }

static void app_restore() {
  if (g_app) leave(console_sink, nullptr, g_app->options.mouse);
  g_app = nullptr;
  console::close();
}

static AssertHandler g_assert_before = nullptr; // the handler open replaced

// Puts the terminal back first, so that what the handler prints can be read.
static void app_on_assert(const char* expr, const char* file, int line) {
  app_restore();
  if (g_assert_before) g_assert_before(expr, file, line);
}

bool Application::open(const AppOptions& opts, Allocator& a) {
  OAT_CHECK(!g_app);
  if (!console::open()) return false;
  *this = Application{};
  options = opts;
  console::Size size = console::size();
  cols = size.cols;
  rows = size.rows;

  g_app = this;
  static bool at_exit = false;
  if (!at_exit) std::atexit(app_restore);
  at_exit = true;
  g_assert_before = set_assert_handler(app_on_assert);
  enter(console_sink, nullptr, options.mouse);

  char term_name[128];
  char colorterm[64];
  DetectHints hints;
  hints.term = console::env("TERM", Span<char>(term_name, sizeof(term_name)));
  hints.colorterm = console::env("COLORTERM", Span<char>(colorterm, sizeof(colorterm)));
  hints.cell_w = size.cell_w;
  hints.cell_h = size.cell_h;
  now_ns = console::now_ns();
  detect = Detect::begin(hints, now_ns, console_sink, nullptr);
  term = Terminal::create(cols, rows, Caps{}, console_sink, nullptr, a);
  allocator = &a;
  next_tick_ns = now_ns + options.tick_ns;
  is_open = true;
  return true;
}

bool Application::wait() {
  Msg unread;
  while (next(unread)) {
  }
  if (quitting) return false;

  u64 timeout = 60ull * 1000 * 1000 * 1000;
  u64 now = console::now_ns();
  if (options.tick_ns) timeout = next_tick_ns > now ? next_tick_ns - now : 0;
  if (input.has_pending()) timeout = min(timeout, input.esc_timeout_ns);
  if (!ready) {
    u64 give_up = detect.start_ns + detect.timeout_ns;
    timeout = min(timeout, give_up > now ? give_up - now : 0);
  }
  console::Event ev = console::wait(Span<u8>(bytes, sizeof(bytes)), timeout);
  now_ns = console::now_ns();
  if (ev.quit) {
    quitting = true;
    return false;
  }

  input.feed(Span<const u8>(bytes, ev.len), now_ns);
  flushed = false;
  if (ev.resized) {
    console::Size size = console::size();
    if (size.cols != cols || size.rows != rows) {
      cols = size.cols;
      rows = size.rows;
      term.resize(cols, rows, *allocator);
      resized = true;
    }
  }
  if (options.tick_ns && now_ns >= next_tick_ns) {
    next_tick_ns = max(next_tick_ns + options.tick_ns, now_ns);
    tick_due = true;
  }
  return true;
}

bool Application::next(Msg& out) {
  // Every message passes Detect first: it takes the terminal's replies, even
  // late ones, and leaves the keys typed while it waited.
  for (;;) {
    while (input.next(out))
      if (!detect.on_msg(out, now_ns)) return true;
    if (flushed) break;
    flushed = true;
    input.flush(now_ns); // a lone Esc becomes a key once it has waited long enough
  }
  if (!ready && detect.poll(now_ns)) {
    ready = true;
    term.set_caps(detect.caps);
  }
  if (resized) {
    resized = false;
    out = Msg::make_resize(cols, rows);
    return true;
  }
  if (tick_due) {
    tick_due = false;
    out = Msg::make_tick(now_ns);
    return true;
  }
  return false;
}

void Application::close() {
  if (!is_open) return;
  is_open = false;
  Allocator& a = *allocator;
  if (term.caps.graphics == Graphics::Kitty) {
    Array<u8> out;
    kitty_delete_all(out, a);
    console::write(out.span());
    out.free(a);
  }
  term.destroy(a);
  app_restore();
  set_assert_handler(g_assert_before);
  g_assert_before = nullptr;
  console::exit_by_signal();
}

} // namespace oat::tui
