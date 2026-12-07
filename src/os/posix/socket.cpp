#include "posix_internal.h"

#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

namespace oat::posix {

using os::detail::fail;
using os::detail::fail_errno;

#if defined(__APPLE__)
static constexpr int SEND_FLAGS = 0; // SO_NOSIGPIPE is set on the socket instead
#else
static constexpr int SEND_FLAGS = MSG_NOSIGNAL;
#endif

static bool set_flag(int fd, int level, int option, int value) {
  return setsockopt(fd, level, option, &value, sizeof(value)) == 0;
}

// Linux sets these atomically in socket() and accept4(); macOS cannot.
static bool make_nonblocking_cloexec_nosigpipe(int fd) {
#if defined(__APPLE__)
  int fl = fcntl(fd, F_GETFL);
  return fl >= 0 && fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0 &&
         fcntl(fd, F_SETFD, FD_CLOEXEC) == 0 && set_flag(fd, SOL_SOCKET, SO_NOSIGPIPE, 1);
#else
  (void)fd;
  return true;
#endif
}

// A new TCP socket, or -1 with the errno in `error`.
static int socket_for(int family, int& error) {
#if defined(__APPLE__)
  int fd = socket(family, SOCK_STREAM, 0);
#else
  int fd = socket(family, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
#endif
  if (fd < 0) {
    error = errno;
  } else if (!make_nonblocking_cloexec_nosigpipe(fd)) {
    error = errno;
    ::close(fd);
    fd = -1;
  }
  return fd;
}

struct SocketAddress {
  sockaddr_storage storage;
  socklen_t size;
};

// A numeric literal; anything with a ':' is IPv6.
// inet_pton is looser on some systems than on others (macOS takes forms that
// glibc refuses), so the shape of the literal is checked here first.
static bool is_ipv4_literal(Str s) {
  u32 fields = 0;
  usize i = 0;
  while (i < s.size()) {
    usize start = i;
    u32 value = 0;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9' && i - start < 3)
      value = value * 10 + static_cast<u32>(s[i++] - '0');
    usize digits = i - start;
    if (digits == 0 || value > 255 || (digits > 1 && s[start] == '0')) return false;
    ++fields;
    if (i == s.size()) break;
    if (s[i] != '.' || ++i == s.size()) return false;
  }
  return fields == 4;
}

static bool is_ipv6_shaped(Str s) {
  for (char c : s) {
    bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    if (!hex && c != ':' && c != '.') return false; // no zone ("%eth0"), no spaces
  }
  return true;
}

static Result<SocketAddress> parse_address(Str address, u16 port) {
  char text[64];
  if (address.size() >= sizeof(text))
    return fail(Error::InvalidArgument, "not a numeric IPv4 or IPv6 address");
  std::memcpy(text, address.data(), address.size());
  text[address.size()] = '\0';
  SocketAddress out;
  std::memset(&out.storage, 0, sizeof(out.storage));
  if (address.find(':') != Str::npos) {
    sockaddr_in6* in6 = reinterpret_cast<sockaddr_in6*>(&out.storage);
    in6->sin6_family = AF_INET6;
    in6->sin6_port = htons(port);
    if (!is_ipv6_shaped(address) || inet_pton(AF_INET6, text, &in6->sin6_addr) != 1)
      return fail(Error::InvalidArgument, "not a numeric IPv4 or IPv6 address");
    out.size = sizeof(sockaddr_in6);
  } else {
    sockaddr_in* in4 = reinterpret_cast<sockaddr_in*>(&out.storage);
    in4->sin_family = AF_INET;
    in4->sin_port = htons(port);
    if (!is_ipv4_literal(address) || inet_pton(AF_INET, text, &in4->sin_addr) != 1)
      return fail(Error::InvalidArgument, "not a numeric IPv4 or IPv6 address");
    out.size = sizeof(sockaddr_in);
  }
  return out;
}

// On failure `error` is the errno.
static Result<int> listen_on(const SocketAddress& addr, bool dual_stack, i32 backlog,
                             int& error) {
  int fd = socket_for(addr.storage.ss_family, error);
  if (fd < 0) return fail_errno(error);
  bool ok = set_flag(fd, SOL_SOCKET, SO_REUSEADDR, 1);
  if (ok && addr.storage.ss_family == AF_INET6)
    ok = set_flag(fd, IPPROTO_IPV6, IPV6_V6ONLY, dual_stack ? 0 : 1);
  ok = ok && bind(fd, reinterpret_cast<const sockaddr*>(&addr.storage), addr.size) == 0 &&
       ::listen(fd, backlog) == 0;
  if (!ok) {
    error = errno;
    ::close(fd);
    return fail_errno(error);
  }
  return fd;
}

Result<int> listen_tcp(Str address, u16 port, i32 backlog) {
  int error = 0;
  if (!address.empty()) {
    OAT_TRY(addr, parse_address(address, port));
    return listen_on(addr, false, backlog, error);
  }
  Result<int> fd = listen_on(*parse_address("::", port), true, backlog, error);
  if (fd || (error != EAFNOSUPPORT && error != EADDRNOTAVAIL)) return fd;
  return listen_on(*parse_address("0.0.0.0", port), false, backlog, error); // no IPv6 here
}

Result<int> connect_tcp(Str address, u16 port) {
  OAT_TRY(addr, parse_address(address, port));
  int error = 0;
  int fd = socket_for(addr.storage.ss_family, error);
  if (fd < 0) return fail_errno(error);
  int result = ::connect(fd, reinterpret_cast<const sockaddr*>(&addr.storage), addr.size);
  if (result != 0 && errno != EINPROGRESS && errno != EINTR) {
    error = errno;
    ::close(fd);
    return fail_errno(error);
  }
  return fd; // connecting; done when it polls writable
}

Result<u16> local_port(int fd) {
  sockaddr_storage addr;
  socklen_t size = sizeof(addr);
  if (getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &size) != 0) return fail_errno(errno);
  if (addr.ss_family == AF_INET6) return ntohs(reinterpret_cast<sockaddr_in6*>(&addr)->sin6_port);
  if (addr.ss_family == AF_INET) return ntohs(reinterpret_cast<sockaddr_in*>(&addr)->sin_port);
  return fail(Error::InvalidArgument, "not an IP socket");
}

Result<Accepted> accept(int listener) {
  sockaddr_storage addr;
  socklen_t size;
  int fd;
  for (;;) {
    size = sizeof(addr);
#if defined(__APPLE__)
    fd = ::accept(listener, reinterpret_cast<sockaddr*>(&addr), &size);
#else
    fd = accept4(listener, reinterpret_cast<sockaddr*>(&addr), &size, SOCK_NONBLOCK | SOCK_CLOEXEC);
#endif
    if (fd >= 0) break;
    if (errno != EINTR && errno != ECONNABORTED) return fail_errno(errno);
  }
  if (!make_nonblocking_cloexec_nosigpipe(fd)) {
    int error = errno;
    ::close(fd);
    return fail_errno(error);
  }
  Accepted out;
  out.fd = fd;
  out.peer_port = 0;
  out.peer_address[0] = '\0';
  if (addr.ss_family == AF_INET6) {
    sockaddr_in6* in6 = reinterpret_cast<sockaddr_in6*>(&addr);
    out.peer_port = ntohs(in6->sin6_port);
    if (IN6_IS_ADDR_V4MAPPED(&in6->sin6_addr)) // "::ffff:1.2.3.4" from a dual-stack listener
      inet_ntop(AF_INET, &in6->sin6_addr.s6_addr[12], out.peer_address, sizeof(out.peer_address));
    else
      inet_ntop(AF_INET6, &in6->sin6_addr, out.peer_address, sizeof(out.peer_address));
  } else if (addr.ss_family == AF_INET) {
    sockaddr_in* in4 = reinterpret_cast<sockaddr_in*>(&addr);
    out.peer_port = ntohs(in4->sin_port);
    inet_ntop(AF_INET, &in4->sin_addr, out.peer_address, sizeof(out.peer_address));
  }
  return out;
}

Result<usize> read(int fd, Span<u8> out) {
  OAT_ASSERT(!out.empty());
  ssize_t n;
  do {
    n = recv(fd, out.data(), out.size(), 0);
  } while (n < 0 && errno == EINTR);
  if (n < 0) return fail_errno(errno);
  if (n == 0) return os::detail::fail(Error::EndOfStream, "the peer closed the connection");
  return static_cast<usize>(n);
}

Result<usize> write(int fd, Span<const u8> bytes) {
  if (bytes.empty()) return usize{0};
  ssize_t n;
  do {
    n = send(fd, bytes.data(), bytes.size(), SEND_FLAGS);
  } while (n < 0 && errno == EINTR);
  if (n < 0) return fail_errno(errno);
  return static_cast<usize>(n);
}

Result<void> set_nodelay(int fd, bool on) {
  if (!set_flag(fd, IPPROTO_TCP, TCP_NODELAY, on ? 1 : 0)) return fail_errno(errno);
  return {};
}

void close(int fd) { ::close(fd); }

} // namespace oat::posix
