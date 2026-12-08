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

/// @header
/// Functions for non-blocking TCP sockets, which are plain file descriptors. Only the `posix` backend has them.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/posix/socket.h>`, or `<oat/posix.h>` for the sockets and the poll loop |
/// | Source | [`include/oat/posix/socket.h`](../../../include/oat/posix/socket.h) |
/// | Library | `oat::posix` |
/// | Namespace | `oat::posix` |
/// | Guide | [A TCP server with the posix backend](../../guide/4-os/05-sockets.md) |
///
/// Every socket that these functions make is non-blocking and close-on-exec, so a program started with `exec` does not inherit it. Addresses are numeric IPv4 or IPv6 literals, such as `"127.0.0.1"` and `"::1"`. The functions look up no names.
///
/// oat's own writes never raise `SIGPIPE`. On Linux, `send` is called with `MSG_NOSIGNAL`. On macOS, `SO_NOSIGPIPE` is set on every socket that oat makes, so the rule holds for those sockets only. oat does not change how the process handles signals, so a program that also writes to sockets through other libraries should ignore `SIGPIPE` itself.
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`posix::Accepted`](socket/Accepted.md) | A connection that `accept` returned, with the address and port of the other end. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`posix::listen_tcp`](socket/listen_tcp.md) | Makes a TCP socket that listens on an address and port. |
/// | [`posix::connect_tcp`](socket/connect_tcp.md) | Starts a TCP connection and returns at once. |
/// | [`posix::local_port`](socket/local_port.md) | Returns the port a socket is bound to. |
/// | [`posix::accept`](socket/accept.md) | Takes the next pending connection on a listening socket. |
/// | [`posix::read`](socket/read.md) | Reads the bytes that have arrived on a socket. |
/// | [`posix::write`](socket/write.md) | Writes what fits in a socket's send buffer. |
/// | [`posix::set_nodelay`](socket/set_nodelay.md) | Turns Nagle's algorithm off or on. |
/// | [`posix::close`](socket/close.md) | Closes a socket. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/posix/poll.h`](poll.md) | `Poller`, which tells when a socket is ready. |
/// | [`oat/os/init.h`](../os/init.md) | `last_error_text`, the system's message for a failure. |
/// | [`oat/net.h`](../net.md) | Sockets on the `sdl3` backend. |

#include "../base.h"

namespace oat::posix {

/// @page listen_tcp  posix::listen_tcp
/// Makes a TCP socket that listens on `address` and `port`, and returns its file descriptor. The socket has `SO_REUSEADDR` set, and it is non-blocking and close-on-exec.
///
/// An empty `address` listens on every interface. The socket listens on IPv6 and IPv4 at once (`"::"` with `IPV6_V6ONLY` off), or on IPv4 alone (`"0.0.0.0"`) where the system has no IPv6. An IPv6 literal listens on IPv6 only.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `address` | A numeric IPv4 or IPv6 literal, such as `"127.0.0.1"` or `"::1"`, or an empty `Str` for every interface. The function looks up no names. |
/// | `port` | The port. Port 0 picks a free port, which [`local_port`](local_port.md) reads back. |
/// | `backlog` | The most connections that may wait for [`accept`](accept.md). It is passed to `listen()`. |
///
/// ## Return value
///
/// The listening socket.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::InvalidArgument` | `address` is not empty and is not a numeric IPv4 or IPv6 literal. An IPv6 literal with a zone, such as `"fe80::1%eth0"`, is refused. |
/// | `Error::PermissionDenied` | The system refused to bind to the port. |
/// | `Error::Io` | `socket()`, `bind()` or `listen()` failed for another reason, for example because the port is in use. |
///
/// [`os::last_error_text`](../../os/init.md) returns the system's message for the failure.
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("127.0.0.1", 0, 16);
/// if (!listener) return;
///
/// Result<u16> port = posix::local_port(*listener);
/// OAT_ASSERT(port && *port != 0);
/// print("listening on port %u\n", *port);
///
/// posix::close(*listener);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::accept`](accept.md) | Takes the next connection from the listening socket. |
/// | [`posix::connect_tcp`](connect_tcp.md) | Starts a connection to a listening socket. |
/// | [`posix::local_port`](local_port.md) | Reads back the port that port 0 picked. |
[[nodiscard]] Result<int> listen_tcp(Str address, u16 port, i32 backlog = 128);

/// @page connect_tcp  posix::connect_tcp
/// Starts a TCP connection to `address` and `port`, and returns the socket at once without waiting for the connection. The socket is non-blocking and close-on-exec.
///
/// The connection is complete when the socket polls writable. A failure to connect shows as an error event from a [`Poller`](../poll/Poller.md), or as the first [`read`](read.md) or [`write`](write.md) failing.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `address` | A numeric IPv4 or IPv6 literal, such as `"127.0.0.1"` or `"::1"`. The function looks up no names. |
/// | `port` | The port to connect to. |
///
/// ## Return value
///
/// The socket, which may still be connecting.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::InvalidArgument` | `address` is not a numeric IPv4 or IPv6 literal. An empty `address` is refused. |
/// | `Error::Io` | `socket()` or `connect()` failed at once, for a reason other than the connection being in progress. |
///
/// [`os::last_error_text`](../../os/init.md) returns the system's message for the failure.
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
/// if (!listener) return;
/// Result<u16> port = posix::local_port(*listener);
/// if (!port) return;
///
/// Result<int> client = posix::connect_tcp("127.0.0.1", *port);
/// OAT_ASSERT(client.has_value());
///
/// Result<int> bad = posix::connect_tcp("localhost", *port);
/// OAT_ASSERT(!bad && bad.error() == Error::InvalidArgument);
///
/// posix::close(*client);
/// posix::close(*listener);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::listen_tcp`](listen_tcp.md) | Makes the socket that the connection reaches. |
/// | [`posix::Poller`](../poll/Poller.md) | Reports when the connection is complete. |
[[nodiscard]] Result<int> connect_tcp(Str address, u16 port);

/// @page local_port  posix::local_port
/// Returns the port that the socket `fd` is bound to. After [`listen_tcp`](listen_tcp.md) with port 0, the function reads back the port that the system picked.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `fd` | An IPv4 or IPv6 socket. |
///
/// ## Return value
///
/// The port, in host byte order.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::InvalidArgument` | `fd` is a socket but not an IPv4 or IPv6 socket. |
/// | `Error::Io` | `getsockname()` failed, for example because `fd` is not a socket. |
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("::1", 0);
/// if (!listener) return;
///
/// Result<u16> port = posix::local_port(*listener);
/// OAT_ASSERT(port.has_value());
/// print("bound to port %u\n", *port);
///
/// posix::close(*listener);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::listen_tcp`](listen_tcp.md) | Binds a socket, to port 0 if asked. |
/// | [`posix::Accepted`](Accepted.md) | Holds the port of the other end of a connection. |
[[nodiscard]] Result<u16> local_port(int fd);

/// @page Accepted  posix::Accepted
/// [`accept`](accept.md) returns an `Accepted` for each new connection. It holds the connection's socket and the address and port of the other end.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `int fd` | The connection's socket. It is non-blocking and close-on-exec. The caller closes it with [`close`](close.md). |
/// | `u16 peer_port` | The port of the other end. |
/// | `char peer_address[48]` | The address of the other end, as numeric text followed by a zero byte. An IPv4 peer that reached an IPv6 socket is written as IPv4, such as `"127.0.0.1"`, not as `"::ffff:127.0.0.1"`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`peer`](Accepted/peer.md) | Returns `peer_address` as a `Str`. |
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
/// if (!listener) return;
///
/// Result<posix::Accepted> conn = posix::accept(*listener);
/// if (conn) {
///   print("%s port %u on descriptor %d\n", conn->peer(), conn->peer_port, conn->fd);
///   posix::close(conn->fd);
/// }
/// posix::close(*listener);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::accept`](accept.md) | Returns an `Accepted`. |
/// | [`posix::close`](close.md) | Closes `fd`. |
struct Accepted {
  int fd;                 // non-blocking, close-on-exec
  u16 peer_port;
  char peer_address[48];  // numeric, NUL-terminated; IPv4-mapped peers as IPv4

  /// @page Accepted/peer  posix::Accepted::peer
  /// ```cpp nocheck
  /// Str peer() const { return Str(peer_address); }
  /// ```
  ///
  /// Returns `peer_address`, the numeric address of the other end of the connection, as a [`Str`](../../../base/Str.md). The `Str` ends before the zero byte.
  ///
  /// ## Return value
  ///
  /// A `Str` that points into `peer_address`. The `Str` is valid for as long as the [`Accepted`](../Accepted.md) is.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// posix::Accepted conn{};
  /// const char text[] = "192.0.2.7";
  /// memcpy(conn.peer_address, text, sizeof(text));
  ///
  /// Str address = conn.peer();
  /// OAT_ASSERT(address == "192.0.2.7");
  /// OAT_ASSERT(address.size() == 9);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`posix::accept`](../accept.md) | Fills in `peer_address`. |
  Str peer() const { return Str(peer_address); }
};

/// @page accept  posix::accept
/// Takes the next pending connection on a listening socket and returns it as an [`Accepted`](Accepted.md). The new socket is non-blocking and close-on-exec. The function does not wait: when no connection is pending, it returns `Error::WouldBlock`.
///
/// A connection that the peer aborted before it was taken is skipped, and the function tries the next one. A signal does not make the function fail.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `listener` | A socket from [`listen_tcp`](listen_tcp.md). |
///
/// ## Return value
///
/// The connection's socket, with the address and port of the other end.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::WouldBlock` | No connection is pending. |
/// | `Error::InvalidArgument` | `listener` is not listening. |
/// | `Error::Io` | `accept()` failed for another reason, for example because the process has run out of descriptors. |
///
/// [`os::last_error_text`](../../os/init.md) returns the system's message for the failure.
///
/// ## Notes
///
/// A [`Poller`](../poll/Poller.md) reports the listening socket readable when a connection is pending. Call `accept` until it returns `Error::WouldBlock` to take every pending connection.
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
/// if (!listener) return;
///
/// for (;;) {
///   Result<posix::Accepted> conn = posix::accept(*listener);
///   if (!conn) {
///     OAT_ASSERT(conn.error() == Error::WouldBlock);   // nobody has connected
///     break;
///   }
///   posix::close(conn->fd);
/// }
/// posix::close(*listener);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::listen_tcp`](listen_tcp.md) | Makes the listening socket. |
/// | [`posix::Accepted`](Accepted.md) | The type it returns. |
/// | [`posix::Poller::wait`](../poll/Poller/wait.md) | Reports when a connection is pending. |
[[nodiscard]] Result<Accepted> accept(int listener);

/// @page read  posix::read
/// Reads the bytes that have arrived on the socket `fd` into `out`, at least one byte and at most `out.size()` bytes, and returns how many it read. The function does not wait: when nothing has arrived, it returns `Error::WouldBlock`. A signal does not make the function fail.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `fd` | A connected socket. |
/// | `out` | Where the bytes go. |
///
/// ## Return value
///
/// The number of bytes read, which is at least 1.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::EndOfStream` | The peer has closed its side of the connection, and every byte it sent has been read. |
/// | `Error::WouldBlock` | Nothing is waiting to be read. |
/// | `Error::Timeout` | The connection timed out. |
/// | `Error::Io` | The connection was reset, a connection from [`connect_tcp`](connect_tcp.md) failed, or `recv()` failed for another reason. |
///
/// [`os::last_error_text`](../../os/init.md) returns the system's message for the failure.
///
/// ## Preconditions
///
/// Asserts that `out` is not empty.
///
/// ## Notes
///
/// The poller is level-triggered, so a socket that still has bytes waiting is reported readable again by the next [`Poller::wait`](../poll/Poller/wait.md). A reader may read once per event or read until `Error::WouldBlock`.
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
/// if (!listener) return;
/// Result<posix::Accepted> conn = posix::accept(*listener);
/// if (!conn) { posix::close(*listener); return; }
///
/// u8 buf[512];
/// Result<usize> n = posix::read(conn->fd, buf);
/// if (n) {
///   print("read %zu bytes\n", *n);
/// } else if (n.error() == Error::EndOfStream) {
///   print("the peer has closed\n");
/// }
///
/// posix::close(conn->fd);
/// posix::close(*listener);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::write`](write.md) | Writes bytes to the socket. |
/// | [`posix::Poller::wait`](../poll/Poller/wait.md) | Reports when there is something to read. |
[[nodiscard]] Result<usize> read(int fd, Span<u8> out);

/// @page write  posix::write
/// Writes as many of `bytes` as fit in the send buffer of the socket `fd`, and returns how many that was. The count can be fewer than `bytes.size()`. The function does not wait, and a signal does not make the function fail.
///
/// `write` queues nothing. The caller keeps the bytes that did not fit and writes them when the socket polls writable.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `fd` | A connected socket. |
/// | `bytes` | The bytes to send. An empty span writes nothing and returns 0. |
///
/// ## Return value
///
/// The number of bytes written.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::WouldBlock` | Nothing fit in the send buffer. |
/// | `Error::Timeout` | The connection timed out. |
/// | `Error::Io` | The peer has gone, a connection from [`connect_tcp`](connect_tcp.md) failed, or `send()` failed for another reason. |
///
/// [`os::last_error_text`](../../os/init.md) returns the system's message for the failure.
///
/// ## Notes
///
/// `write` never raises `SIGPIPE`. On Linux it calls `send()` with `MSG_NOSIGNAL`. On macOS the socket has `SO_NOSIGPIPE`, which oat sets on every socket that [`listen_tcp`](listen_tcp.md), [`connect_tcp`](connect_tcp.md) and [`accept`](accept.md) make. A socket that oat did not make has no such option on macOS.
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
/// if (!listener) return;
/// Result<u16> port = posix::local_port(*listener);
/// if (!port) return;
/// Result<int> client = posix::connect_tcp("127.0.0.1", *port);
/// if (!client) return;
///
/// Str msg = "hello\n";
/// Span<const u8> left(reinterpret_cast<const u8*>(msg.data()), msg.size());
/// Result<usize> n = posix::write(*client, left);
/// if (n) left = left.subspan(*n);   // keep what did not fit for the next writable event
///
/// posix::close(*client);
/// posix::close(*listener);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::read`](read.md) | Reads bytes from the socket. |
/// | [`posix::Interest`](../poll/Interest.md) | `Interest::Write` asks to hear when the socket can take more. |
/// | [`posix::set_nodelay`](set_nodelay.md) | Sends small writes at once. |
[[nodiscard]] Result<usize> write(int fd, Span<const u8> bytes);

/// @page set_nodelay  posix::set_nodelay
/// Turns Nagle's algorithm off when `on` is `true`, and back on when `on` is `false`, by setting `TCP_NODELAY` on the socket `fd`. With Nagle's algorithm off, small messages leave at once instead of waiting to be joined with later ones.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `fd` | A TCP socket. |
/// | `on` | `true` sets `TCP_NODELAY`; `false` clears it. |
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::InvalidArgument` | `setsockopt()` failed with `EINVAL`. |
/// | `Error::Io` | `setsockopt()` failed for another reason, for example because `fd` is not a socket. |
///
/// [`os::last_error_text`](../../os/init.md) returns the system's message for the failure.
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
/// if (!listener) return;
/// Result<u16> port = posix::local_port(*listener);
/// if (!port) return;
/// Result<int> client = posix::connect_tcp("127.0.0.1", *port);
/// if (!client) return;
///
/// OAT_ASSERT(posix::set_nodelay(*client, true).has_value());
///
/// posix::close(*client);
/// posix::close(*listener);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::write`](write.md) | Sends the messages. |
[[nodiscard]] Result<void> set_nodelay(int fd, bool on);

/// @page close  posix::close
/// Closes the descriptor `fd` with one `close()` call. The call is never retried, because after `EINTR` the descriptor is already closed. The function reports no error.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `fd` | A socket from [`listen_tcp`](listen_tcp.md), [`connect_tcp`](connect_tcp.md) or [`accept`](accept.md), or any other descriptor. |
///
/// ## Notes
///
/// Unwatch the descriptor from every [`Poller`](../poll/Poller.md) before closing it. [`Poller::wait`](../poll/Poller/wait.md) asserts that no watched descriptor has been closed.
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
/// if (!listener) return;
///
/// posix::Poller poller;
/// OAT_ASSERT(poller.watch(*listener, posix::Interest::Read, 0, h).has_value());
///
/// OAT_ASSERT(poller.unwatch(*listener).has_value());   // first unwatch
/// posix::close(*listener);                             // then close
/// poller.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::Poller::unwatch`](../poll/Poller/unwatch.md) | Stops watching the descriptor before it is closed. |
void close(int fd);

} // namespace oat::posix
