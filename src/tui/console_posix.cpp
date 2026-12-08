// console_posix.cpp - the console on Linux and macOS: termios raw mode,
// signals through a self-pipe, select() for waiting (macOS poll() does not
// support terminal devices).

#include <oat/tui/console.h>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

namespace oat::tui::console {

static termios g_saved;
static volatile sig_atomic_t g_open = 0;
static volatile sig_atomic_t g_quit_signal = 0;
static volatile sig_atomic_t g_winch = 0;
static int g_pipe[2] = {-1, -1};
static bool g_atexit = false;

static void on_signal(int sig) {
  int saved_errno = errno;
  if (sig == SIGWINCH) {
    g_winch = 1;
  } else if (g_quit_signal != 0) {
    // A second quit signal before the loop has handled the first: restore the
    // terminal and exit.
    if (g_open) tcsetattr(STDIN_FILENO, TCSANOW, &g_saved);
    _exit(128 + sig);
  } else {
    g_quit_signal = sig;
  }
  if (g_pipe[1] >= 0) {
    char c = 0;
    ssize_t r = ::write(g_pipe[1], &c, 1); // a full pipe already wakes the loop
    (void)r;
  }
  errno = saved_errno;
}

static bool nonblocking(int fd) {
  int fl = fcntl(fd, F_GETFL);
  return fl >= 0 && fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0 && fcntl(fd, F_SETFD, FD_CLOEXEC) == 0;
}

bool open() {
  if (g_open) return true; // g_saved already holds the terminal's own state
  if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
    std::fprintf(stderr, "oat: stdin and stdout must be a terminal\n");
    return false;
  }
  if (tcgetattr(STDIN_FILENO, &g_saved) != 0) {
    std::fprintf(stderr, "oat: tcgetattr: %s\n", std::strerror(errno));
    return false;
  }
  if (g_pipe[0] < 0) {
    if (pipe(g_pipe) != 0 || !nonblocking(g_pipe[0]) || !nonblocking(g_pipe[1])) {
      std::fprintf(stderr, "oat: pipe: %s\n", std::strerror(errno));
      return false;
    }
  }

  struct sigaction sa;
  std::memset(&sa, 0, sizeof(sa));
  sa.sa_handler = on_signal;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0; // no SA_RESTART: select and write return EINTR
  for (int sig : {SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGWINCH}) sigaction(sig, &sa, nullptr);

  termios raw = g_saved;
  raw.c_iflag &=
      ~static_cast<tcflag_t>(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
  raw.c_oflag &= ~static_cast<tcflag_t>(OPOST);
  raw.c_lflag &= ~static_cast<tcflag_t>(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
  raw.c_cflag &= ~static_cast<tcflag_t>(CSIZE | PARENB);
  raw.c_cflag |= CS8;
  raw.c_cc[VMIN] = 1;
  raw.c_cc[VTIME] = 0;
  if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) {
    std::fprintf(stderr, "oat: tcsetattr: %s\n", std::strerror(errno));
    for (int sig : {SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGWINCH}) signal(sig, SIG_DFL);
    return false;
  }
  g_open = 1;
  if (!g_atexit) std::atexit(close);
  g_atexit = true;
  return true;
}

void close() {
  if (!g_open) return;
  g_open = 0;
  tcsetattr(STDIN_FILENO, TCSADRAIN, &g_saved);
}

Size size() {
  Size s;
  winsize ws;
  std::memset(&ws, 0, sizeof(ws));
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0 || ws.ws_col == 0 || ws.ws_row == 0) return s;
  s.cols = ws.ws_col;
  s.rows = ws.ws_row;
  if (ws.ws_xpixel && ws.ws_ypixel) {
    s.cell_w = static_cast<u16>(ws.ws_xpixel / ws.ws_col);
    s.cell_h = static_cast<u16>(ws.ws_ypixel / ws.ws_row);
  }
  return s;
}

Event wait(Span<u8> buf, u64 timeout_ns) {
  Event ev;
  fd_set rd;
  FD_ZERO(&rd);
  FD_SET(STDIN_FILENO, &rd);
  FD_SET(g_pipe[0], &rd);
  timeval tv;
  tv.tv_sec = static_cast<time_t>(timeout_ns / 1000000000ull);
  tv.tv_usec = static_cast<suseconds_t>(timeout_ns % 1000000000ull / 1000);
  int nfds = (g_pipe[0] > STDIN_FILENO ? g_pipe[0] : STDIN_FILENO) + 1;
  int n = select(nfds, &rd, nullptr, nullptr, &tv);
  if (n < 0 && errno != EINTR) ev.quit = true;
  if (n > 0 && FD_ISSET(g_pipe[0], &rd)) {
    char drain[64];
    while (::read(g_pipe[0], drain, sizeof(drain)) > 0) {
    }
  }
  if (n > 0 && FD_ISSET(STDIN_FILENO, &rd)) {
    ssize_t r = ::read(STDIN_FILENO, buf.data(), buf.size());
    if (r > 0) ev.len = static_cast<u32>(r);
    else if (r == 0 || (errno != EINTR && errno != EAGAIN)) ev.quit = true; // hung up
  }
  if (g_winch) {
    g_winch = 0;
    ev.resized = true;
  }
  if (g_quit_signal) ev.quit = true;
  return ev;
}

void write(Span<const u8> bytes) {
  const u8* p = bytes.data();
  usize left = bytes.size();
  while (left > 0) {
    ssize_t n = ::write(STDOUT_FILENO, p, left);
    if (n > 0) {
      p += n;
      left -= static_cast<usize>(n);
    } else if (n < 0 && errno == EINTR) {
      continue;
    } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
      fd_set wr;
      FD_ZERO(&wr);
      FD_SET(STDOUT_FILENO, &wr);
      select(STDOUT_FILENO + 1, nullptr, &wr, nullptr, nullptr);
    } else {
      return; // the terminal is gone
    }
  }
}

u64 now_ns() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<u64>(ts.tv_sec) * 1000000000ull + static_cast<u64>(ts.tv_nsec);
}

Str env(const char* name, Span<char> buf) {
  const char* v = std::getenv(name);
  if (!v) return Str();
  usize n = std::strlen(v);
  if (n > buf.size()) return Str();
  std::memcpy(buf.data(), v, n);
  return Str(buf.data(), n);
}

void exit_by_signal() {
  int sig = g_quit_signal;
  if (sig == 0) return;
  std::signal(sig, SIG_DFL);
  std::raise(sig);
  _exit(128 + sig);
}

} // namespace oat::tui::console
