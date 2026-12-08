// oat/posix/poll.h - a single-threaded event loop over poll(2). Only in the
// posix backend (oat_posix).
//
//   posix::Poller poller;
//   OAT_TRY_VOID(poller.watch(listener, posix::Interest::Read, 0, a));
//   posix::Event events[64];
//   for (;;) {
//     OAT_TRY(ready, poller.wait(events));
//     for (u32 i = 0; i < ready.count; ++i) { ... }
//     if (ready.deadline_expired) { ...; poller.clear_deadline(); }
//   }
//
// Level-triggered: a descriptor is reported by every wait() for as long as
// it is ready. So write interest left on with nothing to send makes wait()
// return at once, every time, and the loop spins. Ask for Write only while
// there are unsent bytes.
//
// The poller only ever hands descriptors to poll(). It never reads, writes or
// closes them or changes their flags, so descriptors owned by another library
// can be watched too. libssh, for example: watch ssh_bind_get_fd() and each
// session's ssh_get_fd(), derive the interest from ssh_get_poll_flags(), and
// call back into libssh when they are ready. libssh can also hold decrypted
// data while no descriptor is ready; set the deadline to now_ns() then, so the
// next wait() returns at once and the loop runs it.
#pragma once

/// @header
/// `posix::Poller` is an event loop for one thread over `poll(2)`. It reports which watched file descriptors are ready, and it can wake at a deadline. Only the `posix` backend has it.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/posix/poll.h>`, or `<oat/posix.h>` for the sockets and the poll loop |
/// | Source | [`include/oat/posix/poll.h`](../../../include/oat/posix/poll.h) |
/// | Library | `oat::posix` |
/// | Namespace | `oat::posix` |
/// | Guide | [A TCP server with the posix backend](../../guide/4-os/05-sockets.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`posix::Poller`](poll/Poller.md) | The descriptors to watch, what to watch each for, and a deadline. |
/// | [`posix::Event`](poll/Event.md) | One ready descriptor, as `Poller::wait` reports it. |
/// | [`posix::WaitResult`](poll/WaitResult.md) | The number of events that `Poller::wait` wrote, and whether the deadline has passed. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`posix::Interest`](poll/Interest.md) | What a descriptor is watched for: reading, writing, both or neither. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/posix/socket.h`](socket.md) | The sockets that a `Poller` watches. |
/// | [`oat/os/time.h`](../os/time.md) | `now_ns`, the clock of the deadline. |
/// | [`oat/array.h`](../array.md) | `Array`, the type of `Poller::watches`. |

#include "../array.h"
#include "../base.h"
#include "../memory.h"

namespace oat::posix {

/// @page Interest  posix::Interest
/// Says what a [`Poller`](Poller.md) watches a descriptor for. [`Poller::watch`](Poller/watch_fn.md) takes an `Interest`, and [`Poller::modify`](Poller/modify.md) changes it.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `None` | Reports only hang-ups and errors. |
/// | `Read` | Reports the descriptor when it can be read, and also hang-ups and errors. |
/// | `Write` | Reports the descriptor when it can be written, and also hang-ups and errors. |
/// | `ReadWrite` | Reports the descriptor when it can be read or written, and also hang-ups and errors. |
///
/// ## Notes
///
/// The poller is level-triggered, so a descriptor watched for `Write` is reported by every [`wait`](Poller/wait.md) while its send buffer has room. Ask for `Write` only while there are unsent bytes, and change back to `Read` with [`modify`](Poller/modify.md) once they are sent. Otherwise `wait` returns at once every time and the loop never sleeps.
///
/// On Linux, `Read` also asks `poll()` for `POLLRDHUP`, so that [`Event::hangup`](Event.md) is set as soon as the peer closes its side of a TCP connection.
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
/// if (!listener) return;
///
/// posix::Poller poller;
/// OAT_ASSERT(poller.watch(*listener, posix::Interest::Read, 0, h).has_value());
/// OAT_ASSERT(poller.modify(*listener, posix::Interest::None).has_value());
///
/// OAT_ASSERT(poller.unwatch(*listener).has_value());
/// posix::close(*listener);
/// poller.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::Poller::watch`](Poller/watch_fn.md) | Watches a descriptor for an `Interest`. |
/// | [`posix::Poller::modify`](Poller/modify.md) | Changes the `Interest` of a watched descriptor. |
/// | [`posix::Event`](Event.md) | What `wait` reports for a ready descriptor. |
enum class Interest : u8 {
  None = 0, // only hang-ups and errors are reported
  Read = 1,
  Write = 2,
  ReadWrite = 3,
};

/// @page Event  posix::Event
/// [`Poller::wait`](Poller/wait.md) writes one `Event` for each ready descriptor. More than one of the flags can be set in one `Event`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u64 tag` | The tag that [`watch`](Poller/watch_fn.md) was given for the descriptor. |
/// | `int fd` | The descriptor. |
/// | `bool readable` | Data can be read. It is also set on a hang-up, so that the reader reads what is left and then gets `Error::EndOfStream`. |
/// | `bool writable` | Data can be written. |
/// | `bool hangup` | The peer has closed the connection. |
/// | `bool error` | The descriptor has an error waiting. |
///
/// ## Notes
///
/// The events do not change after `wait` returns. When the handling of one event closes a descriptor, a later event in the same batch can name a descriptor number that already belongs to a new descriptor. Match events by `tag`, and skip the later events of a descriptor that was closed.
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
/// if (!listener) return;
///
/// posix::Poller poller;
/// OAT_ASSERT(poller.watch(*listener, posix::Interest::Read, 7, h).has_value());
/// poller.set_deadline(os::now_ns());
///
/// posix::Event events[8];
/// Result<posix::WaitResult> ready = poller.wait(events);
/// for (u32 i = 0; ready && i < ready->count; ++i) {
///   const posix::Event& e = events[i];
///   OAT_ASSERT(e.tag == 7 && e.fd == *listener);
///   if (e.readable) print("a connection is waiting\n");
/// }
///
/// OAT_ASSERT(poller.unwatch(*listener).has_value());
/// posix::close(*listener);
/// poller.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::Poller::wait`](Poller/wait.md) | Writes the events. |
/// | [`posix::WaitResult`](WaitResult.md) | Says how many events were written. |
/// | [`posix::Interest`](Interest.md) | Chooses which events a descriptor can have. |
struct Event {
  u64 tag;       // what watch() was given
  int fd;
  bool readable; // also set on hangup, so the reader drains and then sees EndOfStream
  bool writable;
  bool hangup;   // the peer has closed
  bool error;    // the descriptor has an error pending
};

/// @page WaitResult  posix::WaitResult
/// [`Poller::wait`](Poller/wait.md) returns a `WaitResult`, which says how many events it wrote and whether the deadline has passed. Both can be true at once: `count` can be above zero when `deadline_expired` is `true`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u32 count` | The number of events written to the start of `out`. |
/// | `bool deadline_expired` | `true` if a deadline is set and `os::now_ns()` has reached it. |
///
/// ## Notes
///
/// The deadline stays set after it passes. Clear it with [`clear_deadline`](Poller/clear_deadline.md) or replace it with [`set_deadline`](Poller/set_deadline.md), or every later `wait` returns at once with `deadline_expired` set.
///
/// ## Example
///
/// ```cpp
/// posix::Poller poller;
/// poller.set_deadline(os::now_ns() + 10 * 1000 * 1000);   // 10 ms
///
/// posix::Event events[4];
/// Result<posix::WaitResult> ready = poller.wait(events);
/// if (ready) {
///   OAT_ASSERT(ready->count == 0 && ready->deadline_expired);
///   poller.clear_deadline();
/// }
/// poller.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`posix::Poller::wait`](Poller/wait.md) | Returns a `WaitResult`. |
/// | [`posix::Event`](Event.md) | The events that `count` counts. |
struct WaitResult {
  u32 count;             // events written to `out`
  bool deadline_expired; // now_ns() has reached the deadline
};

/// @page Poller  posix::Poller
/// A `Poller` is an event loop for one thread over `poll(2)`. It holds a list of file descriptors, what to watch each one for, and an optional deadline. [`wait`](Poller/wait.md) blocks until a watched descriptor is ready or the deadline is reached, and reports the ready descriptors as [`Event`](Event.md)s.
///
/// A `Poller` starts empty. Its memory comes from the [`Allocator`](../../memory/Allocator.md) given to [`watch`](Poller/watch_fn.md), and [`free`](Poller/free.md) releases that memory. The poller never closes a descriptor.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Array<Watch> watches` | The watched descriptors, one entry each. |
/// | `void* pollfds` | One `struct pollfd` for each watch. `wait` fills the array again on every call. Starts as `nullptr`. |
/// | `u32 pollfds_cap` | The number of `pollfd` entries that `pollfds` has room for. Starts at 0. |
/// | `u32 resume` | The index where the next `wait` starts looking, so that every ready descriptor gets its turn. Starts at 0. |
/// | `u64 deadline_ns` | The deadline, as an [`os::now_ns`](../../os/time.md) time. Starts at 0. |
/// | `bool has_deadline` | `true` while a deadline is set. Starts as `false`. |
///
/// ## Member types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Watch`](Poller/Watch.md) | One watched descriptor: the type of an entry of `watches`. |
///
/// ## Member functions
///
/// ### Watching
///
/// | Name | Description |
/// | --- | --- |
/// | [`watch`](Poller/watch_fn.md) | Starts watching a descriptor. |
/// | [`modify`](Poller/modify.md) | Changes what a watched descriptor is watched for. |
/// | [`unwatch`](Poller/unwatch.md) | Stops watching a descriptor. |
///
/// ### Deadline
///
/// | Name | Description |
/// | --- | --- |
/// | [`set_deadline`](Poller/set_deadline.md) | Sets the time at which `wait` returns whether or not a descriptor is ready. |
/// | [`clear_deadline`](Poller/clear_deadline.md) | Removes the deadline. |
///
/// ### Waiting
///
/// | Name | Description |
/// | --- | --- |
/// | [`wait`](Poller/wait.md) | Blocks until a descriptor is ready or the deadline is reached, and reports the ready descriptors. |
/// | [`free`](Poller/free.md) | Releases the poller's memory. |
///
/// ## Notes
///
/// The poller is level-triggered: every `wait` reports a descriptor for as long as it is ready. If [`Interest::Write`](Interest.md) stays on while there is nothing to send, `wait` returns at once every time and the loop never sleeps. Ask for `Interest::Write` only while there are unsent bytes.
///
/// The poller only passes descriptors to `poll()`. It never reads, writes or closes them or changes their flags, so it can watch descriptors that another library owns. For libssh, watch `ssh_bind_get_fd()` and each session's `ssh_get_fd()`, take the interest from `ssh_get_poll_flags()`, and call libssh when they are ready. libssh can hold decrypted data while no descriptor is ready. Set the deadline to `now_ns()` in that case, so that the next `wait` returns at once and the loop handles the data.
///
/// A watched descriptor must stay open until it is unwatched. `wait` asserts that no watched descriptor has been closed.
///
/// ## Example
///
/// ```cpp
/// Result<int> listener = posix::listen_tcp("", 0);
/// if (!listener) return;
///
/// posix::Poller poller;
/// OAT_ASSERT(poller.watch(*listener, posix::Interest::Read, 0, h).has_value());
/// poller.set_deadline(os::now_ns() + 100 * 1000 * 1000);   // 100 ms
///
/// posix::Event events[64];
/// Result<posix::WaitResult> ready = poller.wait(events);
/// if (ready) {
///   for (u32 i = 0; i < ready->count; ++i) {
///     if (events[i].tag == 0 && events[i].readable) {
///       Result<posix::Accepted> peer = posix::accept(*listener);
///       if (peer) posix::close(peer->fd);
///     }
///   }
///   if (ready->deadline_expired) poller.clear_deadline();
/// }
///
/// OAT_ASSERT(poller.unwatch(*listener).has_value());
/// posix::close(*listener);
/// poller.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/posix/socket.h`](../socket.md) | The sockets that a `Poller` watches. |
/// | [`posix::Event`](Event.md) | One ready descriptor. |
/// | [`posix::Interest`](Interest.md) | What a descriptor is watched for. |
struct Poller {
  /// @page Poller/Watch  posix::Poller::Watch
  /// ```cpp nocheck
  /// struct Watch {
  ///   int fd;
  ///   Interest interest;
  ///   u64 tag;
  /// };
  /// ```
  ///
  /// A `Watch` is one watched descriptor. It is the type of an entry of the `watches` array of a [`Poller`](../Poller.md). [`watch`](watch_fn.md) adds an entry, [`modify`](modify.md) changes its `interest`, and [`unwatch`](unwatch.md) removes it.
  ///
  /// ## Data members
  ///
  /// | Member | Description |
  /// | --- | --- |
  /// | `int fd` | The watched descriptor. |
  /// | `Interest interest` | What the descriptor is watched for. |
  /// | `u64 tag` | The tag that every [`Event`](../Event.md) for the descriptor carries. |
  ///
  /// ## Notes
  ///
  /// `unwatch` moves the last entry into the place of the removed one, so the order of `watches` is not the order in which the descriptors were added.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// posix::Poller poller;
  /// OAT_DEFER(poller.free(h));
  ///
  /// Result<void> ok = poller.watch(0, posix::Interest::Read, 7, h);
  /// if (ok) {
  ///   const posix::Poller::Watch& w = poller.watches[0];
  ///   OAT_ASSERT(w.fd == 0 && w.tag == 7);
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Poller::watch`](watch_fn.md) | Adds a `Watch`. |
  /// | [`Event`](../Event.md) | What `wait` reports for a watched descriptor. |
  struct Watch {
    int fd;
    Interest interest;
    u64 tag;
  };
  Array<Watch> watches;
  void* pollfds = nullptr; // a struct pollfd per watch, refilled by wait()
  u32 pollfds_cap = 0;
  u32 resume = 0;          // where wait() starts looking, so no descriptor starves
  u64 deadline_ns = 0;
  bool has_deadline = false;

  /// @page Poller/watch_fn  posix::Poller::watch
  /// Starts watching the descriptor `fd` for `interest`. Every [`Event`](../Event.md) that [`wait`](wait.md) reports for `fd` carries `tag`. Each descriptor can be watched once.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `fd` | The descriptor to watch. The poller does not own it and never closes it. |
  /// | `interest` | What to report the descriptor for. With [`Interest::None`](../Interest.md), only hang-ups and errors are reported. |
  /// | `tag` | A number of the caller's choosing, such as an index or a handle, that tells the caller which connection an event is for. |
  /// | `a` | Supplies the poller's memory. Pass the same allocator to every `watch` and to [`free`](free.md). |
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::InvalidArgument` | `fd` is negative. |
  /// | `Error::AlreadyExists` | `fd` is already watched. |
  ///
  /// ## Complexity
  ///
  /// Linear in the number of watched descriptors, because the function looks for `fd` among them.
  ///
  /// ## Notes
  ///
  /// The poller grows its arrays when the number of watched descriptors passes their capacity, so `watch` allocates only now and then.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
  /// if (!listener) return;
  ///
  /// posix::Poller poller;
  /// OAT_ASSERT(poller.watch(*listener, posix::Interest::Read, 42, h).has_value());
  ///
  /// Result<void> twice = poller.watch(*listener, posix::Interest::Read, 43, h);
  /// OAT_ASSERT(!twice && twice.error() == Error::AlreadyExists);
  ///
  /// OAT_ASSERT(poller.unwatch(*listener).has_value());
  /// posix::close(*listener);
  /// poller.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`posix::Poller::modify`](modify.md) | Changes what a watched descriptor is reported for. |
  /// | [`posix::Poller::unwatch`](unwatch.md) | Stops watching a descriptor. |
  /// | [`posix::Poller::Watch`](Watch.md) | The entry that `watch` adds. |
  [[nodiscard]] Result<void> watch(int fd, Interest interest, u64 tag, Allocator& a);
  /// @page Poller/modify  posix::Poller::modify
  /// Changes what the watched descriptor `fd` is watched for. The tag stays the same. The change takes effect at the next [`wait`](wait.md).
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `fd` | A watched descriptor. |
  /// | `interest` | What to report the descriptor for from now on. |
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::NotFound` | `fd` is not watched. |
  ///
  /// ## Complexity
  ///
  /// Linear in the number of watched descriptors.
  ///
  /// ## Notes
  ///
  /// `modify` may be called while the events of a `wait` are handled. The usual use is to add [`Interest::Write`](../Interest.md) when a [`write`](../../socket/write.md) leaves bytes unsent, and to go back to `Interest::Read` once they are all sent.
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
  /// posix::Poller poller;
  /// OAT_ASSERT(poller.watch(*client, posix::Interest::Read, 0, h).has_value());
  /// OAT_ASSERT(poller.modify(*client, posix::Interest::ReadWrite).has_value());   // bytes to send
  /// OAT_ASSERT(poller.modify(*client, posix::Interest::Read).has_value());        // all sent
  ///
  /// Result<void> missing = poller.modify(*listener, posix::Interest::Read);
  /// OAT_ASSERT(!missing && missing.error() == Error::NotFound);
  ///
  /// OAT_ASSERT(poller.unwatch(*client).has_value());
  /// posix::close(*client);
  /// posix::close(*listener);
  /// poller.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`posix::Poller::watch`](watch_fn.md) | Starts watching a descriptor. |
  /// | [`posix::Interest`](../Interest.md) | The values of `interest`. |
  [[nodiscard]] Result<void> modify(int fd, Interest interest);
  /// @page Poller/unwatch  posix::Poller::unwatch
  /// Stops watching the descriptor `fd`. The descriptor stays open, and the poller's memory is kept for later watches.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `fd` | A watched descriptor. |
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::NotFound` | `fd` is not watched. |
  ///
  /// ## Complexity
  ///
  /// Linear in the number of watched descriptors.
  ///
  /// ## Notes
  ///
  /// Unwatch a descriptor before closing it. [`wait`](wait.md) asserts that no watched descriptor has been closed.
  ///
  /// `unwatch` may be called while the events of a `wait` are handled. The events do not change after `wait` returns, so close a descriptor in this order: unwatch it, close it, and skip any later event in the same batch that carries its tag. The descriptor's number may already belong to a new descriptor.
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
  /// OAT_ASSERT(poller.unwatch(*listener).has_value());
  /// OAT_ASSERT(poller.watches.len == 0);
  ///
  /// Result<void> again = poller.unwatch(*listener);
  /// OAT_ASSERT(!again && again.error() == Error::NotFound);
  ///
  /// posix::close(*listener);
  /// poller.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`posix::Poller::watch`](watch_fn.md) | Starts watching a descriptor. |
  /// | [`posix::close`](../../socket/close.md) | Closes the descriptor after it is unwatched. |
  [[nodiscard]] Result<void> unwatch(int fd);

  /// @page Poller/set_deadline  posix::Poller::set_deadline
  /// Sets the deadline: [`wait`](wait.md) returns once [`os::now_ns`](../../../os/time.md) reaches `ns`, whether or not a descriptor is ready. A new deadline replaces the old one.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `ns` | The deadline, as an `os::now_ns` time. A time that has already passed makes the next `wait` return at once. |
  ///
  /// ## Notes
  ///
  /// The deadline stays set after it passes, so every later `wait` returns at once until the deadline is cleared with [`clear_deadline`](clear_deadline.md) or replaced. A poller with a deadline may wait with no descriptor watched.
  ///
  /// `wait` works out its timeout in whole milliseconds, rounded up. A `wait` in which no descriptor becomes ready therefore does not return before the deadline.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// posix::Poller poller;
  /// u64 start = os::now_ns();
  /// poller.set_deadline(start + 5 * 1000 * 1000);   // 5 ms from now
  ///
  /// posix::Event events[1];
  /// Result<posix::WaitResult> ready = poller.wait(events);
  /// OAT_ASSERT(ready && ready->deadline_expired);
  /// OAT_ASSERT(os::now_ns() >= start + 5 * 1000 * 1000);
  ///
  /// poller.clear_deadline();
  /// poller.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`posix::Poller::clear_deadline`](clear_deadline.md) | Removes the deadline. |
  /// | [`posix::WaitResult`](../WaitResult.md) | Its `deadline_expired` says the deadline has passed. |
  void set_deadline(u64 ns);
  /// @page Poller/clear_deadline  posix::Poller::clear_deadline
  /// Removes the deadline, so that [`wait`](wait.md) blocks until a watched descriptor is ready, however long that takes. Removing a deadline that is not set does nothing.
  ///
  /// ## Notes
  ///
  /// A deadline stays set after it passes. Clear it, or replace it with [`set_deadline`](set_deadline.md), once the work it was set for is done, or every later `wait` returns at once.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// posix::Poller poller;
  /// poller.set_deadline(os::now_ns());
  /// OAT_ASSERT(poller.has_deadline);
  ///
  /// poller.clear_deadline();
  /// OAT_ASSERT(!poller.has_deadline);
  /// poller.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`posix::Poller::set_deadline`](set_deadline.md) | Sets the deadline. |
  void clear_deadline();

  /// @page Poller/wait  posix::Poller::wait
  /// Blocks until a watched descriptor is ready or the deadline is reached, then writes one [`Event`](../Event.md) for each ready descriptor into `out`, up to `out.size()` events. A signal does not end the wait early: the function works out the time left to the deadline and waits again.
  ///
  /// When more descriptors are ready than `out` has room for, the next `wait` reports the rest. Each `wait` starts looking after the last descriptor that the one before it reported, so that every ready descriptor gets its turn.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `out` | Where the events go. |
  ///
  /// ## Return value
  ///
  /// A [`WaitResult`](../WaitResult.md): how many events were written to the start of `out`, and whether the deadline has passed.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::InvalidArgument` | `poll()` failed with `EINVAL`, for example because more descriptors are watched than the process may have open. |
  /// | `Error::Io` | `poll()` failed for another reason. |
  ///
  /// [`os::last_error_text`](../../../os/init.md) returns the system's message for the failure.
  ///
  /// ## Preconditions
  ///
  /// Asserts that a descriptor is watched or a deadline is set.
  ///
  /// Asserts that no watched descriptor has been closed.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of watched descriptors.
  ///
  /// ## Notes
  ///
  /// The poller is level-triggered: a descriptor is reported by every `wait` for as long as it is ready.
  ///
  /// [`watch`](watch_fn.md), [`modify`](modify.md) and [`unwatch`](unwatch.md) may be called while the events are handled. The events do not change after `wait` returns, so close a descriptor in this order: unwatch it, close it, and skip any later event in the same batch that carries its tag. The descriptor's number may already belong to a new descriptor.
  ///
  /// In a build without asserts, a closed descriptor that is still watched is reported with `error` set.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
  /// if (!listener) return;
  ///
  /// posix::Poller poller;
  /// OAT_ASSERT(poller.watch(*listener, posix::Interest::Read, 0, h).has_value());
  /// poller.set_deadline(os::now_ns() + 50 * 1000 * 1000);   // 50 ms
  ///
  /// posix::Event events[16];
  /// Result<posix::WaitResult> ready = poller.wait(events);
  /// if (ready) {
  ///   print("%u ready, deadline %s\n", ready->count,
  ///         ready->deadline_expired ? "passed" : "not passed");
  /// }
  ///
  /// OAT_ASSERT(poller.unwatch(*listener).has_value());
  /// posix::close(*listener);
  /// poller.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`posix::Event`](../Event.md) | What `wait` writes for each ready descriptor. |
  /// | [`posix::WaitResult`](../WaitResult.md) | What `wait` returns. |
  /// | [`posix::Poller::set_deadline`](set_deadline.md) | Sets the time at which `wait` returns. |
  [[nodiscard]] Result<WaitResult> wait(Span<Event> out);

  /// @page Poller/free  posix::Poller::free
  /// Releases the poller's memory and leaves it empty, with no descriptor watched. The function closes no descriptor and does not change the deadline.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator that was given to [`watch`](watch_fn.md). |
  ///
  /// ## Notes
  ///
  /// The poller can be used again after `free`. A poller that never watched a descriptor holds no memory.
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
  /// poller.free(h);                       // the listener stays open
  /// OAT_ASSERT(poller.watches.len == 0);
  /// posix::close(*listener);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`posix::Poller::unwatch`](unwatch.md) | Stops watching one descriptor and keeps the memory. |
  /// | [`posix::close`](../../socket/close.md) | Closes a descriptor, which `free` does not do. |
  void free(Allocator& a);
};

} // namespace oat::posix
