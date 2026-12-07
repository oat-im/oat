// console_windows.cpp - the console on Windows 10 1809 and later: virtual
// terminal input and output, UTF-8 code pages, ReadConsoleInputW for input.
//
// ReadFile on a UTF-8 console input corrupts non-ASCII characters, so input
// is read as records and converted from UTF-16 here. With
// ENABLE_VIRTUAL_TERMINAL_INPUT the key records carry the VT sequences the
// terminal sends, one UTF-16 unit per record.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "console.h"

#include <cstdio>
#include <cstdlib>

using namespace oat;

static HANDLE g_in = INVALID_HANDLE_VALUE;
static HANDLE g_out = INVALID_HANDLE_VALUE;
static DWORD g_in_mode = 0;
static DWORD g_out_mode = 0;
static UINT g_in_cp = 0;
static UINT g_out_cp = 0;
static volatile LONG g_open = 0;
static volatile LONG g_quit = 0;
static bool g_atexit = false;
static WCHAR g_high = 0;     // a high surrogate waiting for its pair
static ConsoleSize g_size;   // the size the last wait saw

static void console_restore() {
  if (InterlockedExchange(&g_open, 0) == 0) return;
  SetConsoleMode(g_in, g_in_mode);
  SetConsoleMode(g_out, g_out_mode);
  SetConsoleCP(g_in_cp);
  SetConsoleOutputCP(g_out_cp);
}

// Runs on a thread of its own.
static BOOL WINAPI console_on_ctrl(DWORD type) {
  switch (type) {
  case CTRL_C_EVENT:
  case CTRL_BREAK_EVENT:
    InterlockedExchange(&g_quit, 1); // the loop sees it at its next tick
    return TRUE;
  case CTRL_CLOSE_EVENT:
  case CTRL_LOGOFF_EVENT:
  case CTRL_SHUTDOWN_EVENT:
    InterlockedExchange(&g_quit, 1);
    console_restore();
    return FALSE;
  default:
    return FALSE;
  }
}

bool console_open() {
  g_in = GetStdHandle(STD_INPUT_HANDLE);
  g_out = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD in_mode = 0;
  DWORD out_mode = 0;
  if (!GetConsoleMode(g_in, &in_mode) || !GetConsoleMode(g_out, &out_mode)) {
    std::fprintf(stderr, "oat_tui_dashboard: stdin and stdout must be a console\n");
    return false;
  }
  g_in_mode = in_mode;
  g_out_mode = out_mode;
  g_in_cp = GetConsoleCP();
  g_out_cp = GetConsoleOutputCP();

  DWORD raw_in = in_mode;
  raw_in &= ~static_cast<DWORD>(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT);
  raw_in |= ENABLE_VIRTUAL_TERMINAL_INPUT | ENABLE_WINDOW_INPUT;
  DWORD raw_out = out_mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING |
                  DISABLE_NEWLINE_AUTO_RETURN;
  if (!SetConsoleMode(g_in, raw_in)) {
    std::fprintf(stderr, "oat_tui_dashboard: this console has no virtual terminal input "
                         "(Windows 10 1809 or later is needed)\n");
    return false;
  }
  if (!SetConsoleMode(g_out, raw_out)) {
    SetConsoleMode(g_in, in_mode);
    std::fprintf(stderr, "oat_tui_dashboard: this console has no virtual terminal output\n");
    return false;
  }
  SetConsoleOutputCP(CP_UTF8);
  SetConsoleCP(CP_UTF8);
  InterlockedExchange(&g_open, 1);
  SetConsoleCtrlHandler(console_on_ctrl, TRUE);
  if (!g_atexit) std::atexit(console_close);
  g_atexit = true;
  g_size = console_size();
  return true;
}

void console_close() {
  console_restore();
  SetConsoleCtrlHandler(console_on_ctrl, FALSE);
}

ConsoleSize console_size() {
  ConsoleSize s;
  CONSOLE_SCREEN_BUFFER_INFO info;
  if (!GetConsoleScreenBufferInfo(g_out, &info)) return s;
  // The window, not the buffer: conhost's buffer is often thousands of rows.
  s.cols = static_cast<u16>(info.srWindow.Right - info.srWindow.Left + 1);
  s.rows = static_cast<u16>(info.srWindow.Bottom - info.srWindow.Top + 1);
  return s;
}

static u32 console_utf8(u32 cp, u8* out) {
  if (cp < 0x80) {
    out[0] = static_cast<u8>(cp);
    return 1;
  }
  if (cp < 0x800) {
    out[0] = static_cast<u8>(0xc0 | (cp >> 6));
    out[1] = static_cast<u8>(0x80 | (cp & 0x3f));
    return 2;
  }
  if (cp < 0x10000) {
    out[0] = static_cast<u8>(0xe0 | (cp >> 12));
    out[1] = static_cast<u8>(0x80 | ((cp >> 6) & 0x3f));
    out[2] = static_cast<u8>(0x80 | (cp & 0x3f));
    return 3;
  }
  out[0] = static_cast<u8>(0xf0 | (cp >> 18));
  out[1] = static_cast<u8>(0x80 | ((cp >> 12) & 0x3f));
  out[2] = static_cast<u8>(0x80 | ((cp >> 6) & 0x3f));
  out[3] = static_cast<u8>(0x80 | (cp & 0x3f));
  return 4;
}

// Appends one UTF-16 unit as UTF-8; a surrogate pair may span two records.
static u32 console_unit(WCHAR unit, u8* out) {
  u32 n = 0;
  if (unit >= 0xd800 && unit < 0xdc00) {
    if (g_high) n += console_utf8(0xfffd, out);
    g_high = unit;
    return n;
  }
  if (unit >= 0xdc00 && unit < 0xe000) {
    if (!g_high) return console_utf8(0xfffd, out);
    u32 cp =
        0x10000 + ((static_cast<u32>(g_high) - 0xd800) << 10) + (static_cast<u32>(unit) - 0xdc00);
    g_high = 0;
    return console_utf8(cp, out);
  }
  if (g_high) {
    n += console_utf8(0xfffd, out);
    g_high = 0;
  }
  return n + console_utf8(unit, out + n);
}

ConsoleEvent console_wait(Span<u8> buf, u64 timeout_ns) {
  ConsoleEvent ev;
  u64 ms = (timeout_ns + 999999) / 1000000;
  DWORD wait_ms = ms > 60000 ? 60000 : static_cast<DWORD>(ms);
  if (WaitForSingleObject(g_in, wait_ms) == WAIT_OBJECT_0) {
    DWORD avail = 0;
    GetNumberOfConsoleInputEvents(g_in, &avail);
    INPUT_RECORD records[64];
    DWORD count = 0;
    DWORD want = avail < 64 ? avail : 64;
    if (want > 0 && ReadConsoleInputW(g_in, records, want, &count)) {
      for (DWORD i = 0; i < count; ++i) {
        const INPUT_RECORD& r = records[i];
        if (r.EventType == WINDOW_BUFFER_SIZE_EVENT) {
          ev.resized = true;
          continue;
        }
        if (r.EventType != KEY_EVENT) continue;
        const KEY_EVENT_RECORD& k = r.Event.KeyEvent;
        if (!k.bKeyDown || k.uChar.UnicodeChar == 0) continue;
        WORD repeat = k.wRepeatCount ? k.wRepeatCount : 1;
        for (WORD j = 0; j < repeat && ev.len + 8 <= buf.size(); ++j)
          ev.len += console_unit(k.uChar.UnicodeChar, buf.data() + ev.len);
      }
    }
  }
  // Some consoles resize the window without a buffer event; compare as well.
  ConsoleSize now = console_size();
  if (now.cols != g_size.cols || now.rows != g_size.rows) ev.resized = true;
  g_size = now;
  if (g_quit) ev.quit = true;
  return ev;
}

void console_write(Span<const u8> bytes) {
  const u8* p = bytes.data();
  usize left = bytes.size();
  while (left > 0) {
    DWORD chunk = left > 0x10000 ? 0x10000 : static_cast<DWORD>(left);
    DWORD written = 0;
    if (!WriteFile(g_out, p, chunk, &written, nullptr) || written == 0) return;
    p += written;
    left -= written;
  }
}

u64 console_now_ns() {
  static LARGE_INTEGER freq = {};
  if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
  LARGE_INTEGER t;
  QueryPerformanceCounter(&t);
  u64 ticks = static_cast<u64>(t.QuadPart);
  u64 f = static_cast<u64>(freq.QuadPart);
  return ticks / f * 1000000000ull + ticks % f * 1000000000ull / f;
}

Str console_env(const char* name, Span<char> buf) {
  DWORD size = buf.size() > 0x7fffffff ? 0x7fffffff : static_cast<DWORD>(buf.size());
  DWORD n = GetEnvironmentVariableA(name, buf.data(), size);
  if (n == 0 || n >= size) return Str(); // unset, or too long (n is then the size needed)
  return Str(buf.data(), n);
}

void console_exit_by_signal() {}
