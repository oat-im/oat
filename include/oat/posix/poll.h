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

#include "../array.h"
#include "../base.h"
#include "../memory.h"

namespace oat::posix {

enum class Interest : u8 {
  None = 0, // only hang-ups and errors are reported
  Read = 1,
  Write = 2,
  ReadWrite = 3,
};

struct Event {
  u64 tag;       // what watch() was given
  int fd;
  bool readable; // also set on hangup, so the reader drains and then sees EndOfStream
  bool writable;
  bool hangup;   // the peer has closed
  bool error;    // the descriptor has an error pending
};

struct WaitResult {
  u32 count;             // events written to `out`
  bool deadline_expired; // now_ns() has reached the deadline
};

// Starts empty; release its storage with free(). Closes nothing.
struct Poller {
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

  // `tag` comes back in every Event for `fd`. AlreadyExists if `fd` is
  // already watched; each descriptor is watched once.
  [[nodiscard]] Result<void> watch(int fd, Interest interest, u64 tag, Allocator& a);
  // NotFound if `fd` is not watched.
  [[nodiscard]] Result<void> modify(int fd, Interest interest);
  [[nodiscard]] Result<void> unwatch(int fd);

  // wait() returns once os::now_ns() reaches `ns`, ready or not. The
  // deadline stays until it is cleared or replaced: after it fires, every
  // wait() returns at once until then.
  void set_deadline(u64 ns);
  void clear_deadline();

  // Blocks until a watched descriptor is ready or the deadline is reached,
  // then reports up to out.size() ready descriptors. If more are ready, the
  // rest are reported by the next wait(), which starts after the last one
  // reported here. A signal does not end the wait early.
  //
  // watch(), modify() and unwatch() may be called while handling the events.
  // The events are a snapshot, so to close a descriptor: unwatch it, close
  // it, and skip any later event in this batch that carries its tag (its fd
  // may already belong to a new descriptor).
  //
  // A watched descriptor must stay open: closing one without unwatching it
  // first trips an assert.
  [[nodiscard]] Result<WaitResult> wait(Span<Event> out);

  void free(Allocator& a);
};

} // namespace oat::posix
