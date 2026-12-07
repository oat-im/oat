// oat/posix/socket.h - non-blocking TCP sockets as plain descriptors. Only in
// the posix backend (oat_posix).
//
// Every socket made here is non-blocking and close-on-exec. Addresses are
// numeric IPv4 or IPv6 literals ("127.0.0.1", "::1"); there is no name lookup.
//
// oat's own writes never raise SIGPIPE: send() is called with MSG_NOSIGNAL on
// Linux, and SO_NOSIGPIPE is set on every socket oat makes on macOS (so on
// macOS this holds for those sockets only). oat does not change the process's
// signal dispositions, so a program that also writes to descriptors through
// other libraries should ignore SIGPIPE itself.
#pragma once

#include "../base.h"

namespace oat::posix {

// A listening TCP socket on `address` and `port`, with SO_REUSEADDR set.
// An empty address listens on every interface, IPv6 and IPv4 at once ("::"
// with IPV6_V6ONLY off), or on IPv4 alone ("0.0.0.0") where the system has
// no IPv6. An IPv6 literal listens on IPv6 only. Port 0 picks a free port:
// read it back with local_port(). InvalidArgument if the address is not a
// numeric literal.
[[nodiscard]] Result<int> listen_tcp(Str address, u16 port, i32 backlog = 128);

// Starts connecting to `address` and `port`. Returns at once: the connection
// is complete when the descriptor polls writable, and a failure shows as an
// error event, or as the first read or write failing.
[[nodiscard]] Result<int> connect_tcp(Str address, u16 port);

// The port a socket is bound to.
[[nodiscard]] Result<u16> local_port(int fd);

struct Accepted {
  int fd;                 // non-blocking, close-on-exec
  u16 peer_port;
  char peer_address[48];  // numeric, NUL-terminated; IPv4-mapped peers as IPv4

  Str peer() const { return Str(peer_address); }
};

// The next pending connection on a listening socket. WouldBlock if there is
// none.
[[nodiscard]] Result<Accepted> accept(int listener);

// Reads at most out.size() bytes, at least one. EndOfStream once the peer has
// closed its side and everything it sent has been read; WouldBlock if nothing
// is waiting; Io if the connection was reset. `out` must not be empty.
[[nodiscard]] Result<usize> read(int fd, Span<u8> out);

// Writes what fits in the socket's send buffer and returns how many bytes
// that was, which can be fewer than asked for. Nothing is queued: the caller
// keeps the rest and writes it when the descriptor polls writable.
// WouldBlock if nothing fit; Io if the peer has gone.
[[nodiscard]] Result<usize> write(int fd, Span<const u8> bytes);

// Turns Nagle's algorithm off (TCP_NODELAY), for small messages that must
// leave at once.
[[nodiscard]] Result<void> set_nodelay(int fd, bool on);

// Closes the descriptor with a single close(), never retried: after EINTR it
// is already closed. Unwatch it from any Poller first.
void close(int fd);

} // namespace oat::posix
