// oat/net.h - oat_net: TCP and UDP sockets and address resolution, over
// SDL3_net. Sockets only: reliability, ordering, encryption and replication
// are left to the caller.
//
// Every call returns at once except resolve(), TcpStream::drain() and
// wait_for_input(), which take a timeout. After a function returns an error
// other than WouldBlock, oat::os::last_error_text() has the details.
//
// The handle structs here are plain values, like the rest of oat: copying one
// copies the handle, and exactly one copy must be closed or released.
#pragma once

/// @header
/// TCP and UDP sockets and address resolution, built on SDL3_net. The header covers sockets only: reliability, ordering, encryption and replication are left to the caller.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/net.h>`. No umbrella header includes it. |
/// | Source | [`include/oat/net.h`](../../include/oat/net.h) |
/// | Library | `oat::net`, which needs the `sdl3` backend (`oat::sdl3`) and SDL3_net |
/// | Namespace | `oat::net` |
/// | Guide | [Networking with SDL3_net](../guide/4-os/06-net.md) |
///
/// Every function returns at once except `resolve`, `TcpStream::drain` and `wait_for_input`, which take a timeout in milliseconds. After a function returns an error other than `Error::WouldBlock`, `os::last_error_text()` has the details.
///
/// The handle structs are plain values. Copying one copies the handle, and exactly one of the copies must be closed or released.
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Address`](net/Address.md) | A counted reference to a resolved address. |
/// | [`TcpStream`](net/TcpStream.md) | One TCP connection. |
/// | [`TcpListener`](net/TcpListener.md) | A TCP server socket that accepts connections. |
/// | [`UdpSocket`](net/UdpSocket.md) | A UDP socket that sends and receives single packets. |
/// | [`Datagram`](net/Datagram.md) | Describes one packet that `UdpSocket::receive` copied. |
/// | [`Socket`](net/Socket.md) | Holds the handle of any of the three sockets, for `wait_for_input`. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`init`](net/init.md) | Starts SDL3_net. |
/// | [`shutdown`](net/shutdown.md) | Stops SDL3_net. |
/// | [`resolve`](net/resolve.md) | Turns a host name or a numeric address into an `Address`. |
/// | [`live_address_count`](net/live_address_count.md) | Returns the number of `Address` references alive, in debug builds. |
/// | [`wait_for_input`](net/wait_for_input.md) | Sleeps until a socket is ready or a timeout passes. |
///
/// ## Constants
///
/// | Name | Description |
/// | --- | --- |
/// | [`MAX_DATAGRAM_SIZE`](net/MAX_DATAGRAM_SIZE.md) | The largest payload of one UDP datagram over IPv4. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/os/init.h`](os/init.md) | `os::last_error_text`, which has the details of the last error. |
/// | [`oat/os/jobs.h`](os/jobs.md) | Jobs, for running `resolve` off the main thread. |
/// | [`oat/posix/socket.h`](posix/socket.md) | Sockets over the POSIX calls, without SDL3_net. |
/// | [`oat/base.h`](base.md) | `Result`, `Error` and `Span`. |

#include "base.h"

struct NET_Address;
struct NET_StreamSocket;
struct NET_Server;
struct NET_DatagramSocket;

namespace oat::net {

/// @page init  net::init
/// Starts SDL3_net. Call it after [`os::init`](../os/init.md).
///
/// ## Return value
///
/// Nothing on success.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::Unknown` | SDL3_net fails to start. `os::last_error_text()` has the details. |
///
/// ## Example
///
/// ```cpp
/// if (Result<void> started = net::init(); !started) {
///   print("net: %s\n", os::last_error_text());
///   return;
/// }
/// // ... use sockets ...
/// net::shutdown();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`net::shutdown`](shutdown.md) | Stops SDL3_net. |
/// | [`oat/os/init.h`](../os/init.md) | `os::init` and `os::last_error_text`. |
[[nodiscard]] Result<void> init();
/// @page shutdown  net::shutdown
/// Stops SDL3_net.
///
/// ## Example
///
/// ```cpp
/// if (!net::init()) return;
/// Result<net::UdpSocket> socket = net::UdpSocket::bind(0);
/// if (socket) socket->close();
/// net::shutdown();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`net::init`](init.md) | Starts SDL3_net. |
void shutdown();

/// @page Address  net::Address
/// A `net::Address` is a counted reference to an address that SDL3_net owns. [`resolve`](resolve.md), [`retain`](Address/retain.md) and [`UdpSocket::receive`](UdpSocket/receive.md) each give out a new reference, and each reference must be released once with [`release`](Address/release.md).
///
/// An `Address` is a plain value. Copying one copies the pointer and does not add a reference, so exactly one of the copies must be released. An `Address` whose `handle` is `nullptr` is empty.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `NET_Address* handle` | The SDL3_net address, or `nullptr` for none. It starts as `nullptr`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`text`](Address/text.md) | Returns the numeric form of the address, such as `127.0.0.1`. |
/// | [`same_host`](Address/same_host.md) | Tests whether two addresses refer to the same host. |
/// | [`retain`](Address/retain.md) | Returns a second reference to the same address. |
/// | [`release`](Address/release.md) | Drops this reference and empties the address. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`resolve`](resolve.md) | Turns a host name or a numeric address into an `Address`. |
/// | [`live_address_count`](live_address_count.md) | Returns the number of references alive, in debug builds. |
///
/// ## Example
///
/// ```cpp
/// if (!net::init()) return;
///
/// Result<net::Address> local = net::resolve("127.0.0.1");
/// if (local) {
///   net::Address kept = local->retain();
///   OAT_ASSERT(kept.same_host(*local));
///   print("%s\n", kept.text());                     // 127.0.0.1
///   kept.release();
///   local->release();
/// }
/// net::shutdown();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`net::resolve`](resolve.md) | Makes an `Address`. |
/// | [`net::Datagram`](Datagram.md) | Carries the `Address` of a packet's sender. |
struct Address {
  NET_Address* handle = nullptr;

  /// @page Address/text  net::Address::text
  /// Returns the numeric form of the address, such as `127.0.0.1`.
  ///
  /// ## Return value
  ///
  /// A view of the text, which stays valid while the address is alive. The view is empty if `handle` is `nullptr` or if SDL3_net has no text for the address.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  ///
  /// net::Address none;
  /// OAT_ASSERT(none.text().empty());
  ///
  /// Result<net::Address> local = net::resolve("127.0.0.1");
  /// if (local) {
  ///   print("%s\n", local->text());                   // 127.0.0.1
  ///   local->release();
  /// }
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`net::resolve`](../resolve.md) | Turns text into an address. |
  /// | [`same_host`](same_host.md) | Compares two addresses without their text. |
  Str text() const;
  /// @page Address/same_host  net::Address::same_host
  /// Tests whether this address and `other` refer to the same host. A server can use it to recognise a known peer without keeping the address of every sender.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `other` | The address to compare with. |
  ///
  /// ## Return value
  ///
  /// `true` if SDL3_net compares the two addresses as equal. If either address is empty, `true` only if both are empty.
  ///
  /// ## Notes
  ///
  /// The port is not part of an `Address`, so two packets from different ports on one host have the same host. Compare [`Datagram::port`](../Datagram.md) as well to tell them apart.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  ///
  /// Result<net::Address> a = net::resolve("127.0.0.1");
  /// Result<net::Address> b = net::resolve("127.0.0.1");
  /// if (a && b) OAT_ASSERT(a->same_host(*b));
  /// if (a) a->release();
  /// if (b) b->release();
  ///
  /// net::Address none;
  /// OAT_ASSERT(none.same_host(net::Address{}));
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`text`](text.md) | Returns the numeric form of the address. |
  /// | [`UdpSocket::receive`](../UdpSocket/receive.md) | Gives the sender of each packet as an `Address`. |
  bool same_host(const Address& other) const;
  /// @page Address/retain  net::Address::retain
  /// Returns a second reference to the same address. The new reference must be released on its own, and the address stays alive until every reference is released.
  ///
  /// ## Return value
  ///
  /// The new reference. If this address is empty, the result is empty too and nothing is counted.
  ///
  /// ## Notes
  ///
  /// Use `retain` to keep an address beyond the life of the reference you were given, for example to store the sender of a packet in a table of peers while the receive loop releases its own reference.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  ///
  /// Result<net::Address> local = net::resolve("127.0.0.1");
  /// if (local) {
  ///   net::Address stored = local->retain();
  ///   local->release();
  ///   print("%s\n", stored.text());                   // still alive: 127.0.0.1
  ///   stored.release();
  /// }
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`release`](release.md) | Drops a reference. |
  /// | [`net::live_address_count`](../live_address_count.md) | Counts the references alive. |
  Address retain() const;
  /// @page Address/release  net::Address::release
  /// Drops this reference and sets `handle` to `nullptr`. SDL3_net frees the address when its last reference is dropped.
  ///
  /// ## Notes
  ///
  /// `release` does nothing to an empty address, so calling it twice on the same `Address` object is safe. Calling it on two copies of one reference drops two references, which is a bug.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  ///
  /// Result<net::Address> local = net::resolve("127.0.0.1");
  /// if (local) {
  ///   local->release();
  ///   OAT_ASSERT(local->handle == nullptr);
  ///   local->release();                               // does nothing
  /// }
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`retain`](retain.md) | Adds a reference. |
  /// | [`net::live_address_count`](../live_address_count.md) | Shows a missing `release` in debug builds. |
  void release();
};

/// @page live_address_count  net::live_address_count
/// Returns the number of [`net::Address`](Address.md) references that are alive. Every [`resolve`](resolve.md), every [`Address::retain`](Address/retain.md) of a non-empty address and every [`Datagram::from`](Datagram.md) filled in by [`UdpSocket::receive`](UdpSocket/receive.md) adds one. Every [`Address::release`](Address/release.md) of a non-empty address removes one.
///
/// ## Return value
///
/// The number of live references when the library is built with `OAT_DEBUG`, and 0 otherwise.
///
/// ## Notes
///
/// A number that keeps rising means that a `release` is missing. The usual cause is a receive loop that skips a packet early and never releases its sender.
///
/// The count is an atomic counter, so it is correct when addresses are made and released on several threads.
///
/// ## Example
///
/// ```cpp
/// if (!net::init()) return;
/// u32 before = net::live_address_count();
///
/// Result<net::Address> local = net::resolve("127.0.0.1");
/// if (local) {
///   print("%u live\n", net::live_address_count());   // before + 1 in a debug build
///   local->release();
/// }
/// OAT_ASSERT(net::live_address_count() == before);
/// net::shutdown();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Address::release`](Address/release.md) | Removes one reference from the count. |
/// | [`Address::retain`](Address/retain.md) | Adds one reference to the count. |
u32 live_address_count();

/// @page resolve  net::resolve
/// Turns a host name or a numeric address into a [`net::Address`](Address.md). The call blocks until the lookup finishes or the timeout passes.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `host` | A host name, such as `example.com`, or a numeric address, such as `127.0.0.1`. |
/// | `timeout_ms` | How long to wait, in milliseconds. A negative value waits forever. |
///
/// ## Return value
///
/// The address. The caller owns this reference and must call [`release`](Address/release.md) on it once.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::NotFound` | The name does not resolve. |
/// | `Error::Timeout` | No answer came within `timeout_ms`. `os::last_error_text()` is "address resolution timed out". |
/// | `Error::Unknown` | The lookup could not be started. |
///
/// ## Notes
///
/// A slow DNS server holds the calling thread for the whole timeout. Call `resolve` from a [job](../os/jobs.md), not from the thread that draws.
///
/// After a timeout the lookup may still be running inside SDL3_net. The function drops its own reference before it returns, so nothing is left for the caller to release.
///
/// ## Example
///
/// ```cpp
/// if (!net::init()) return;
///
/// Result<net::Address> host = net::resolve("localhost", 2000);
/// if (host) {
///   print("localhost is %s\n", host->text());        // 127.0.0.1 or ::1
///   host->release();
/// } else if (host.error() == Error::Timeout) {
///   print("no answer in time\n");
/// }
/// net::shutdown();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`net::Address`](Address.md) | The type returned. |
/// | [`Address::release`](Address/release.md) | Drops the reference that `resolve` gives out. |
/// | [`oat/os/jobs.h`](../os/jobs.md) | Jobs, for running `resolve` off the main thread. |
[[nodiscard]] Result<Address> resolve(Str host, i32 timeout_ms = 10000);

/// @page TcpStream  net::TcpStream
/// A `net::TcpStream` is one TCP connection, either made by [`connect`](TcpStream/connect.md) or accepted by a [`TcpListener`](TcpListener.md). Reads and writes never block.
///
/// A `TcpStream` is a plain value. Copying one copies the handle, and exactly one of the copies must be closed.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `NET_StreamSocket* handle` | The SDL3_net socket, or `nullptr` for none. It starts as `nullptr`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`connect`](TcpStream/connect.md) | Starts connecting to a port at an address. |
/// | [`connect_status`](TcpStream/connect_status.md) | Tests whether the connection has been made. |
/// | [`read`](TcpStream/read.md) | Copies received bytes into a buffer. |
/// | [`write`](TcpStream/write.md) | Sends bytes, or queues what cannot be sent yet. |
/// | [`pending_writes`](TcpStream/pending_writes.md) | Returns the number of bytes still queued by `write`. |
/// | [`drain`](TcpStream/drain.md) | Waits until the queued bytes have gone out. |
/// | [`close`](TcpStream/close.md) | Closes the stream at once. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`wait_for_input`](wait_for_input.md) | Sleeps until a stream has bytes to read or finishes connecting. |
///
/// ## Notes
///
/// The queue behind `write` has no limit. If the other side reads more slowly than the program writes, the queued bytes pile up in memory. Holding back is the caller's job: check `pending_writes` and stop writing while it is large.
///
/// `close` throws away anything still queued. To be sure that the last write is sent, call `drain` before `close`.
///
/// Every member function except `connect`, `pending_writes` and `close` asserts that `handle` is not `nullptr`.
///
/// ## Example
///
/// ```cpp
/// if (!net::init()) return;
/// Result<net::Address> server = net::resolve("127.0.0.1");
/// if (!server) return;
///
/// Result<net::TcpStream> stream = net::TcpStream::connect(*server, 8080);
/// if (stream) {
///   net::Socket watch[] = {*stream};
///   if (net::wait_for_input(watch, 2000) && stream->connect_status()) {
///     const u8 request[] = {'p', 'i', 'n', 'g', '\n'};
///     if (stream->write(request)) (void)stream->drain(1000);
///   }
///   stream->close();
/// }
/// server->release();
/// net::shutdown();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`net::TcpListener`](TcpListener.md) | Accepts incoming streams. |
/// | [`net::UdpSocket`](UdpSocket.md) | Sends single packets instead of a stream. |
struct TcpStream {
  NET_StreamSocket* handle = nullptr;

  /// @page TcpStream/connect  net::TcpStream::connect
  /// Starts connecting to `port` at `address` and returns at once. Poll [`connect_status`](connect_status.md), or sleep in [`wait_for_input`](../wait_for_input.md), until the stream is connected before reading or writing.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `address` | The host to connect to, from [`resolve`](../resolve.md). |
  /// | `port` | The TCP port on that host. |
  ///
  /// ## Return value
  ///
  /// A stream that is connecting. The caller must [`close`](close.md) it.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::Io` | The socket cannot be made. |
  ///
  /// A refused or failed connection is not reported here. [`connect_status`](connect_status.md) reports it later.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `address` is not empty.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::Address> host = net::resolve("127.0.0.1");
  /// if (!host) return;
  ///
  /// Result<net::TcpStream> stream = net::TcpStream::connect(*host, 8080);
  /// if (stream) {
  ///   Result<void> status = stream->connect_status();
  ///   OAT_ASSERT(status || status.error() == Error::WouldBlock || status.error() == Error::Io);
  ///   stream->close();
  /// }
  /// host->release();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`connect_status`](connect_status.md) | Tells when the connection is made. |
  /// | [`TcpListener::accept`](../TcpListener/accept.md) | Makes a stream on the server side. |
  [[nodiscard]] static Result<TcpStream> connect(const Address& address, u16 port);

  /// @page TcpStream/connect_status  net::TcpStream::connect_status
  /// Tests whether a stream started by [`connect`](connect.md) has finished connecting.
  ///
  /// ## Return value
  ///
  /// Nothing once the stream is connected.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::WouldBlock` | The stream is still connecting. |
  /// | `Error::Io` | The connection was refused or failed. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `handle` is not `nullptr`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::Address> host = net::resolve("127.0.0.1");
  /// if (!host) return;
  ///
  /// Result<net::TcpStream> stream = net::TcpStream::connect(*host, 8080);
  /// if (stream) {
  ///   Result<void> status = stream->connect_status();
  ///   while (!status && status.error() == Error::WouldBlock) {
  ///     net::Socket watch[] = {*stream};
  ///     (void)net::wait_for_input(watch, 100);
  ///     status = stream->connect_status();
  ///   }
  ///   if (status) print("connected\n");
  ///   else print("refused\n");
  ///   stream->close();
  /// }
  /// host->release();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`connect`](connect.md) | Starts the connection. |
  /// | [`net::wait_for_input`](../wait_for_input.md) | Sleeps until a pending connect finishes. |
  [[nodiscard]] Result<void> connect_status();

  /// @page TcpStream/read  net::TcpStream::read
  /// Copies bytes that have arrived on the stream into `out`. The call never blocks.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `out` | Receives the bytes. One call copies at most 2,147,483,647 bytes, however large `out` is. |
  ///
  /// ## Return value
  ///
  /// The number of bytes copied, which is at least 1.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::WouldBlock` | Nothing has arrived. |
  /// | `Error::Io` | The connection is closed or broken. Close the stream then. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `handle` is not `nullptr`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::TcpListener> listener = net::TcpListener::listen(8080);
  /// if (!listener) return;
  ///
  /// Result<net::TcpStream> client = listener->accept();
  /// if (client) {
  ///   u8 buffer[512];
  ///   Result<u32> got = client->read(buffer);
  ///   if (got) print("%u bytes\n", *got);
  ///   else if (got.error() == Error::Io) print("closed\n");
  ///   client->close();
  /// }
  /// listener->close();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`write`](write.md) | Sends bytes. |
  /// | [`net::wait_for_input`](../wait_for_input.md) | Sleeps until there is something to read. |
  [[nodiscard]] Result<u32> read(Span<u8> out);

  /// @page TcpStream/write  net::TcpStream::write
  /// Sends `bytes`, or queues what cannot be sent yet. The call never blocks.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `bytes` | The bytes to send. An empty span sends nothing and succeeds. |
  ///
  /// ## Return value
  ///
  /// Nothing once every byte has been sent or queued.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::Io` | The connection is closed or broken. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `handle` is not `nullptr`.
  ///
  /// ## Notes
  ///
  /// The queue has no limit. If the other side reads more slowly than the program writes, the queued bytes pile up in memory. Holding back is the caller's job: check [`pending_writes`](pending_writes.md) and stop writing while it is large.
  ///
  /// SDL3_net takes at most 1,073,741,824 bytes in one call, so `write` passes a larger span on in parts. If a later part fails, the earlier parts are already queued.
  ///
  /// [`close`](close.md) throws away the queue. Call [`drain`](drain.md) first to be sure that the last write goes out.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::Address> host = net::resolve("127.0.0.1");
  /// if (!host) return;
  ///
  /// Result<net::TcpStream> stream = net::TcpStream::connect(*host, 8080);
  /// if (stream) {
  ///   const u8 line[] = {'h', 'e', 'l', 'l', 'o', '\n'};
  ///   if (stream->pending_writes() < 64 * 1024) {
  ///     if (!stream->write(line)) print("write failed: %s\n", os::last_error_text());
  ///   }
  ///   stream->close();
  /// }
  /// host->release();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`read`](read.md) | Receives bytes. |
  /// | [`pending_writes`](pending_writes.md) | Returns how much is still queued. |
  /// | [`drain`](drain.md) | Waits until the queue is empty. |
  [[nodiscard]] Result<void> write(Span<const u8> bytes);

  /// @page TcpStream/pending_writes  net::TcpStream::pending_writes
  /// Returns the number of bytes that [`write`](write.md) has queued and that have not yet been handed to the system.
  ///
  /// ## Return value
  ///
  /// The number of queued bytes. Returns 0 for a stream whose `handle` is `nullptr`, and 0 if SDL3_net reports an error.
  ///
  /// ## Notes
  ///
  /// The queue behind `write` has no limit. Check `pending_writes` before each write and hold back while it is large, so that a slow reader on the other side cannot fill memory.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// net::TcpStream none;
  /// OAT_ASSERT(none.pending_writes() == 0);
  ///
  /// if (!net::init()) return;
  /// Result<net::Address> host = net::resolve("127.0.0.1");
  /// if (!host) return;
  /// Result<net::TcpStream> stream = net::TcpStream::connect(*host, 8080);
  /// if (stream) {
  ///   const u8 chunk[256] = {};
  ///   while (stream->pending_writes() < 16 * 1024) {
  ///     if (!stream->write(chunk)) break;
  ///   }
  ///   stream->close();
  /// }
  /// host->release();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`write`](write.md) | Adds to the queue. |
  /// | [`drain`](drain.md) | Waits until the queue is empty. |
  u32 pending_writes();

  /// @page TcpStream/drain  net::TcpStream::drain
  /// Blocks until every byte queued by [`write`](write.md) has been handed to the system, or the timeout passes.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `timeout_ms` | How long to wait, in milliseconds. A negative value waits forever, and 0 only checks. |
  ///
  /// ## Return value
  ///
  /// The number of bytes still queued. 0 means that all of them went out.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::Io` | The connection broke. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `handle` is not `nullptr`.
  ///
  /// ## Notes
  ///
  /// [`close`](close.md) throws away anything still queued, so call `drain` before `close` when the last write matters.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::Address> host = net::resolve("127.0.0.1");
  /// if (!host) return;
  ///
  /// Result<net::TcpStream> stream = net::TcpStream::connect(*host, 8080);
  /// if (stream) {
  ///   const u8 goodbye[] = {'b', 'y', 'e', '\n'};
  ///   (void)stream->write(goodbye);
  ///   Result<u32> left = stream->drain(1000);
  ///   if (left && *left > 0) print("%u bytes not sent\n", *left);
  ///   stream->close();
  /// }
  /// host->release();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`pending_writes`](pending_writes.md) | Returns how much is queued without waiting. |
  /// | [`close`](close.md) | Closes the stream and throws away the queue. |
  [[nodiscard]] Result<u32> drain(i32 timeout_ms);

  /// @page TcpStream/close  net::TcpStream::close
  /// Closes the stream at once and sets `handle` to `nullptr`. Anything still queued by [`write`](write.md) is thrown away.
  ///
  /// ## Notes
  ///
  /// `close` does nothing to a stream whose `handle` is `nullptr`. To be sure that the last write is sent, call [`drain`](drain.md) first.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::Address> host = net::resolve("127.0.0.1");
  /// if (!host) return;
  ///
  /// Result<net::TcpStream> stream = net::TcpStream::connect(*host, 8080);
  /// if (stream) {
  ///   (void)stream->drain(1000);
  ///   stream->close();
  ///   OAT_ASSERT(stream->handle == nullptr);
  /// }
  /// host->release();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`drain`](drain.md) | Sends the queue before the stream is closed. |
  /// | [`TcpListener::close`](../TcpListener/close.md) | Closes a listener. |
  void close();
};

/// @page TcpListener  net::TcpListener
/// A `net::TcpListener` waits for TCP connections on one port and hands each one out as a [`TcpStream`](TcpStream.md).
///
/// A `TcpListener` is a plain value. Copying one copies the handle, and exactly one of the copies must be closed.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `NET_Server* handle` | The SDL3_net server, or `nullptr` for none. It starts as `nullptr`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`listen`](TcpListener/listen.md) | Starts listening on a port. |
/// | [`accept`](TcpListener/accept.md) | Returns the next waiting connection. |
/// | [`close`](TcpListener/close.md) | Stops listening. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`wait_for_input`](wait_for_input.md) | Sleeps until a connection is waiting. |
///
/// ## Example
///
/// ```cpp
/// if (!net::init()) return;
/// Result<net::Address> loopback = net::resolve("127.0.0.1");
/// if (!loopback) return;
///
/// Result<net::TcpListener> listener = net::TcpListener::listen(8080, &*loopback);
/// if (listener) {
///   net::Socket watch[] = {*listener};
///   if (Result<u32> ready = net::wait_for_input(watch, 5000); ready && *ready > 0) {
///     if (Result<net::TcpStream> client = listener->accept()) client->close();
///   }
///   listener->close();
/// }
/// loopback->release();
/// net::shutdown();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`net::TcpStream`](TcpStream.md) | The connection that `accept` returns. |
/// | [`net::UdpSocket`](UdpSocket.md) | A socket for single packets. |
struct TcpListener {
  NET_Server* handle = nullptr;

  /// @page TcpListener/listen  net::TcpListener::listen
  /// Starts listening for TCP connections on `port`, on every local address or only on `local` if one is given.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `port` | The TCP port to listen on. |
  /// | `local` | The local address to listen on, or `nullptr` for every local address. Pass the loopback address to keep a development server or tool off the network. |
  ///
  /// ## Return value
  ///
  /// The listener. The caller must [`close`](close.md) it.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::Io` | The server cannot be made. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::Address> loopback = net::resolve("127.0.0.1");
  /// if (!loopback) return;
  ///
  /// Result<net::TcpListener> listener = net::TcpListener::listen(8080, &*loopback);
  /// if (!listener) print("cannot listen: %s\n", os::last_error_text());
  /// else listener->close();
  ///
  /// loopback->release();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`accept`](accept.md) | Takes the next connection. |
  /// | [`UdpSocket::bind`](../UdpSocket/bind.md) | Opens a UDP socket on a port. |
  [[nodiscard]] static Result<TcpListener> listen(u16 port, const Address* local = nullptr);

  /// @page TcpListener/accept  net::TcpListener::accept
  /// Returns the next waiting connection, already connected. The call never blocks.
  ///
  /// ## Return value
  ///
  /// The connection as a [`TcpStream`](../TcpStream.md). The caller must [`close`](../TcpStream/close.md) it.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::WouldBlock` | No connection is waiting. |
  /// | `Error::Io` | The accept failed. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `handle` is not `nullptr`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::TcpListener> listener = net::TcpListener::listen(8080);
  /// if (!listener) return;
  ///
  /// for (;;) {
  ///   Result<net::TcpStream> client = listener->accept();
  ///   if (!client) break;                             // WouldBlock: nobody else is waiting
  ///   const u8 hello[] = {'h', 'i', '\n'};
  ///   (void)client->write(hello);
  ///   (void)client->drain(1000);
  ///   client->close();
  /// }
  /// listener->close();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`listen`](listen.md) | Makes the listener. |
  /// | [`net::wait_for_input`](../wait_for_input.md) | Sleeps until a connection is waiting. |
  [[nodiscard]] Result<TcpStream> accept();

  /// @page TcpListener/close  net::TcpListener::close
  /// Stops listening and sets `handle` to `nullptr`. `close` does nothing to a listener whose `handle` is `nullptr`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::TcpListener> listener = net::TcpListener::listen(8080);
  /// if (listener) {
  ///   listener->close();
  ///   OAT_ASSERT(listener->handle == nullptr);
  /// }
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`listen`](listen.md) | Starts listening. |
  /// | [`TcpStream::close`](../TcpStream/close.md) | Closes a stream. |
  void close();
};

/// @page Datagram  net::Datagram
/// A `net::Datagram` describes one packet that [`UdpSocket::receive`](UdpSocket/receive.md) copied into the caller's buffer. The bytes themselves are in that buffer, not in the `Datagram`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Address from` | The sender. The caller owns this reference and must call `from.release()` when done with it. |
/// | `u16 port` | The sender's port. It starts as 0. |
/// | `u32 size` | The number of bytes copied into the buffer. It starts as 0. |
/// | `bool truncated` | `true` if the packet was larger than the buffer. The bytes that did not fit are lost. It starts as `false`. |
///
/// ## Notes
///
/// Release `from` on every path, including a path that skips the packet. A missing release shows as a rising [`live_address_count`](live_address_count.md) in debug builds.
///
/// ## Example
///
/// ```cpp
/// if (!net::init()) return;
/// Result<net::UdpSocket> socket = net::UdpSocket::bind(9000);
/// if (!socket) return;
///
/// u8 buffer[1500];
/// Result<net::Datagram> got = socket->receive(buffer);
/// if (got) {
///   if (!got->truncated) print("%u bytes from %s port %u\n", got->size, got->from.text(), got->port);
///   got->from.release();
/// }
/// socket->close();
/// net::shutdown();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`UdpSocket::receive`](UdpSocket/receive.md) | Fills in a `Datagram`. |
/// | [`net::Address`](Address.md) | The type of `from`. |
struct Datagram {
  Address from; // the sender. Yours: call from.release() when done with it.
  u16 port = 0; // the sender's port
  u32 size = 0; // bytes copied into the caller's buffer
  bool truncated = false; // the packet was larger than the buffer
};

/// @page MAX_DATAGRAM_SIZE  net::MAX_DATAGRAM_SIZE
/// The largest payload, in bytes, that one UDP datagram can carry over IPv4: 65,535 bytes less the IP and UDP headers. [`UdpSocket::send`](UdpSocket/send.md) returns `Error::InvalidArgument` for anything longer.
///
/// ## Notes
///
/// A packet that must cross the internet without being split into fragments should stay under about 1,200 bytes.
///
/// ## Example
///
/// ```cpp
/// static u8 buffer[net::MAX_DATAGRAM_SIZE];
/// OAT_ASSERT(sizeof(buffer) == 65507);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`UdpSocket::send`](UdpSocket/send.md) | Sends a packet of 1 to `MAX_DATAGRAM_SIZE` bytes. |
/// | [`UdpSocket::receive`](UdpSocket/receive.md) | Copies a packet into a buffer. |
inline constexpr u32 MAX_DATAGRAM_SIZE = 65507;

/// @page UdpSocket  net::UdpSocket
/// A `net::UdpSocket` sends and receives single packets. Neither sending nor receiving blocks.
///
/// A `UdpSocket` is a plain value. Copying one copies the handle, and exactly one of the copies must be closed.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `NET_DatagramSocket* handle` | The SDL3_net socket, or `nullptr` for none. It starts as `nullptr`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`bind`](UdpSocket/bind.md) | Opens a socket on a local port. |
/// | [`send`](UdpSocket/send.md) | Sends one packet to a port at an address. |
/// | [`receive`](UdpSocket/receive.md) | Copies the next packet into a buffer. |
/// | [`close`](UdpSocket/close.md) | Closes the socket. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`wait_for_input`](wait_for_input.md) | Sleeps until a packet has arrived. |
///
/// ## Notes
///
/// The socket does not resend lost packets or put packets in order. Reliability and ordering are left to the caller.
///
/// ## Example
///
/// ```cpp
/// if (!net::init()) return;
/// Result<net::Address> loopback = net::resolve("127.0.0.1");
/// if (!loopback) return;
///
/// Result<net::UdpSocket> server = net::UdpSocket::bind(9000, &*loopback);
/// Result<net::UdpSocket> client = net::UdpSocket::bind(0, &*loopback);
/// if (server && client) {
///   const u8 hello[] = {'h', 'i'};
///   (void)client->send(*loopback, 9000, hello);
///
///   net::Socket watch[] = {*server};
///   if (Result<u32> ready = net::wait_for_input(watch, 1000); ready && *ready > 0) {
///     u8 buffer[1500];
///     if (Result<net::Datagram> got = server->receive(buffer)) {
///       print("%u bytes from %s port %u\n", got->size, got->from.text(), got->port);
///       got->from.release();
///     }
///   }
/// }
/// if (server) server->close();
/// if (client) client->close();
/// loopback->release();
/// net::shutdown();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`net::Datagram`](Datagram.md) | What `receive` reports about a packet. |
/// | [`net::MAX_DATAGRAM_SIZE`](MAX_DATAGRAM_SIZE.md) | The largest packet that `send` accepts. |
/// | [`net::TcpStream`](TcpStream.md) | A connection that carries a stream of bytes. |
struct UdpSocket {
  NET_DatagramSocket* handle = nullptr;

  /// @page UdpSocket/bind  net::UdpSocket::bind
  /// Opens a UDP socket on `port`, on every local address or only on `local` if one is given.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `port` | The local UDP port. 0 lets the system pick one, which suits a client. |
  /// | `local` | The local address to bind, or `nullptr` for every local address. |
  ///
  /// ## Return value
  ///
  /// The socket. The caller must [`close`](close.md) it.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::Io` | The socket cannot be made. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  ///
  /// Result<net::UdpSocket> server = net::UdpSocket::bind(9000);   // every local address
  /// Result<net::UdpSocket> client = net::UdpSocket::bind(0);      // any free port
  /// if (!server) print("port 9000: %s\n", os::last_error_text());
  ///
  /// if (server) server->close();
  /// if (client) client->close();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`send`](send.md) | Sends a packet from the socket. |
  /// | [`TcpListener::listen`](../TcpListener/listen.md) | Opens a TCP port instead. |
  [[nodiscard]] static Result<UdpSocket> bind(u16 port, const Address* local = nullptr);

  /// @page UdpSocket/send  net::UdpSocket::send
  /// Sends `bytes` as one packet to `port` at `address`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `address` | The host to send to. The caller keeps its reference. |
  /// | `port` | The UDP port on that host. |
  /// | `bytes` | The payload, 1 to [`MAX_DATAGRAM_SIZE`](../MAX_DATAGRAM_SIZE.md) bytes. |
  ///
  /// ## Return value
  ///
  /// Nothing on success.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::InvalidArgument` | `bytes` is empty or longer than `MAX_DATAGRAM_SIZE`. `os::last_error_text()` is "a datagram must be 1 to 65507 bytes". |
  /// | `Error::Io` | The send fails. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `handle` is not `nullptr` and that `address` is not empty.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::Address> peer = net::resolve("127.0.0.1");
  /// Result<net::UdpSocket> socket = net::UdpSocket::bind(0);
  /// if (peer && socket) {
  ///   const u8 ping[] = {1, 2, 3, 4};
  ///   if (!socket->send(*peer, 9000, ping)) print("send: %s\n", os::last_error_text());
  ///
  ///   Result<void> empty = socket->send(*peer, 9000, Span<const u8>{});
  ///   OAT_ASSERT(!empty && empty.error() == Error::InvalidArgument);
  /// }
  /// if (socket) socket->close();
  /// if (peer) peer->release();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`receive`](receive.md) | Receives a packet. |
  /// | [`net::MAX_DATAGRAM_SIZE`](../MAX_DATAGRAM_SIZE.md) | The largest payload `send` accepts. |
  [[nodiscard]] Result<void> send(const Address& address, u16 port, Span<const u8> bytes);

  /// @page UdpSocket/receive  net::UdpSocket::receive
  /// Copies the next packet that has arrived into `buffer`. The call never blocks.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `buffer` | Receives the payload. If the packet is larger, the bytes that do not fit are lost. |
  ///
  /// ## Return value
  ///
  /// A [`Datagram`](../Datagram.md) with the sender, the sender's port, the number of bytes copied and whether the packet was cut short. The caller owns `datagram.from` and must [`release`](../Address/release.md) it.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::WouldBlock` | No packet has arrived. |
  /// | `Error::Io` | The receive failed. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `handle` is not `nullptr`.
  ///
  /// ## Notes
  ///
  /// Each call takes one packet. To empty the socket, call `receive` until it returns `Error::WouldBlock`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::UdpSocket> socket = net::UdpSocket::bind(9000);
  /// if (!socket) return;
  ///
  /// static u8 buffer[net::MAX_DATAGRAM_SIZE];
  /// for (;;) {
  ///   Result<net::Datagram> got = socket->receive(buffer);
  ///   if (!got) break;                                // WouldBlock once the queue is empty
  ///   print("%u bytes from %s\n", got->size, got->from.text());
  ///   got->from.release();
  /// }
  /// socket->close();
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`send`](send.md) | Sends a packet. |
  /// | [`net::Datagram`](../Datagram.md) | What `receive` returns. |
  /// | [`net::live_address_count`](../live_address_count.md) | Shows a sender that was never released. |
  [[nodiscard]] Result<Datagram> receive(Span<u8> buffer);

  /// @page UdpSocket/close  net::UdpSocket::close
  /// Closes the socket and sets `handle` to `nullptr`. `close` does nothing to a socket whose `handle` is `nullptr`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// if (!net::init()) return;
  /// Result<net::UdpSocket> socket = net::UdpSocket::bind(0);
  /// if (socket) {
  ///   socket->close();
  ///   OAT_ASSERT(socket->handle == nullptr);
  /// }
  /// net::shutdown();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`bind`](bind.md) | Opens a socket. |
  /// | [`TcpStream::close`](../TcpStream/close.md) | Closes a TCP stream. |
  void close();
};

/// @page Socket  net::Socket
/// A `net::Socket` holds the handle of a [`TcpStream`](TcpStream.md), a [`TcpListener`](TcpListener.md) or a [`UdpSocket`](UdpSocket.md), so that [`wait_for_input`](wait_for_input.md) can take a list of any of them. A `Socket` owns nothing. The stream, listener or UDP socket that it was made from must still be closed.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `void* handle` | The handle of the socket, or `nullptr` for none. It starts as `nullptr`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [(constructor)](Socket/Socket.md) | Makes an empty `Socket`, or one from a stream, a listener or a UDP socket. |
///
/// ## Example
///
/// ```cpp
/// if (!net::init()) return;
/// Result<net::TcpListener> tcp = net::TcpListener::listen(8080);
/// Result<net::UdpSocket> udp = net::UdpSocket::bind(9000);
/// if (tcp && udp) {
///   net::Socket watch[] = {*tcp, *udp};
///   if (Result<u32> ready = net::wait_for_input(watch, 1000)) print("%u ready\n", *ready);
/// }
/// if (tcp) tcp->close();
/// if (udp) udp->close();
/// net::shutdown();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`net::wait_for_input`](wait_for_input.md) | Takes a list of `Socket`. |
struct Socket {
  void* handle = nullptr;

  /// @page Socket/Socket  net::Socket::Socket
  /// ```cpp nocheck
  /// Socket() = default;                                  // (1)
  /// Socket(const TcpStream& s) : handle(s.handle) {}     // (2)
  /// Socket(const TcpListener& l) : handle(l.handle) {}   // (3)
  /// Socket(const UdpSocket& u) : handle(u.handle) {}     // (4)
  /// ```
  ///
  /// Makes a [`Socket`](../Socket.md).
  ///
  /// 1. Makes an empty `Socket`, whose `handle` is `nullptr`.
  /// 2. Copies the handle of a TCP stream.
  /// 3. Copies the handle of a TCP listener.
  /// 4. Copies the handle of a UDP socket.
  ///
  /// Constructors (2) to (4) are not `explicit`, so a stream, a listener or a UDP socket can be written where a `Socket` is expected, as in the list given to [`wait_for_input`](../wait_for_input.md).
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `s` | The stream whose handle is copied. |
  /// | `l` | The listener whose handle is copied. |
  /// | `u` | The UDP socket whose handle is copied. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// net::Socket none;
  /// OAT_ASSERT(none.handle == nullptr);
  ///
  /// net::UdpSocket udp;
  /// net::Socket from_udp = udp;                       // implicit: copies udp.handle
  /// OAT_ASSERT(from_udp.handle == nullptr);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`net::wait_for_input`](../wait_for_input.md) | Takes a list of `Socket`. |
  Socket() = default;
  Socket(const TcpStream& s) : handle(s.handle) {}
  Socket(const TcpListener& l) : handle(l.handle) {}
  Socket(const UdpSocket& u) : handle(u.handle) {}
};

/// @page wait_for_input  net::wait_for_input
/// Sleeps until at least one socket in `sockets` has something to read or accept, or a pending connect finishes, or the timeout passes.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `sockets` | The sockets to watch. Each one converts from a [`TcpStream`](TcpStream.md), a [`TcpListener`](TcpListener.md) or a [`UdpSocket`](UdpSocket.md). |
/// | `timeout_ms` | How long to wait, in milliseconds. A negative number waits forever, and 0 only checks. |
///
/// ## Return value
///
/// The number of sockets that are ready, which is 0 if the timeout passed. The number does not say which sockets are ready, so try each of them.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::Io` | The wait failed. |
///
/// ## Preconditions
///
/// Checks that `sockets` has no more than 2,147,483,647 elements.
///
/// ## Notes
///
/// With more than 64 sockets, the function allocates a temporary list from [`heap()`](../memory.md) and frees it before it returns.
///
/// ## Example
///
/// ```cpp
/// if (!net::init()) return;
/// Result<net::UdpSocket> udp = net::UdpSocket::bind(9000);
/// if (!udp) return;
///
/// net::Socket watch[] = {*udp};
/// Result<u32> ready = net::wait_for_input(watch, 500);
/// if (ready && *ready == 0) print("nothing in 500 ms\n");
/// if (ready && *ready > 0) {
///   u8 buffer[1500];
///   if (Result<net::Datagram> got = udp->receive(buffer)) got->from.release();
/// }
/// udp->close();
/// net::shutdown();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`net::Socket`](Socket.md) | The type of each element of `sockets`. |
/// | [`TcpStream::connect_status`](TcpStream/connect_status.md) | Tells whether a pending connect has finished. |
[[nodiscard]] Result<u32> wait_for_input(Span<const Socket> sockets, i32 timeout_ms);

} // namespace oat::net
