#include "test.h"

#include <oat/oat.h>
#include <oat/os.h>
#include <oat/posix.h>

#include <atomic>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace oat;

static const u64 MS = 1000 * 1000;

// A connected pair made outside oat, the way another library would.
struct Pair {
  int a = -1;
  int b = -1;

  static Pair make() {
    Pair p;
    int fds[2];
    CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    p.a = fds[0];
    p.b = fds[1];
    return p;
  }
  void close() {
    if (a >= 0) ::close(a);
    if (b >= 0) ::close(b);
    a = b = -1;
  }
};

static bool send_byte(int fd) {
  char c = 'x';
  return ::write(fd, &c, 1) == 1;
}

TEST(posix_poll_deadline_without_descriptors_ready) {
  Allocator h = heap();
  Pair p = Pair::make();
  posix::Poller poller;
  CHECK(poller.watch(p.a, posix::Interest::Read, 1, h).has_value());
  posix::Event events[4];

  u64 start = os::now_ns();
  poller.set_deadline(start + 100 * MS);
  Result<posix::WaitResult> r = poller.wait(events);
  u64 waited = os::now_ns() - start;
  CHECK(r && r->count == 0 && r->deadline_expired);
  CHECK(waited >= 100 * MS && waited < 5000 * MS);

  // The deadline stays until it is cleared: the next wait returns at once.
  start = os::now_ns();
  r = poller.wait(events);
  CHECK(r && r->count == 0 && r->deadline_expired);
  CHECK(os::now_ns() - start < 1000 * MS);

  // A deadline in the past is due now, and so is one that is exactly now.
  poller.set_deadline(0);
  r = poller.wait(events);
  CHECK(r && r->deadline_expired);

  // Not expired when a descriptor is what ended the wait.
  poller.set_deadline(os::now_ns() + 60000 * MS);
  CHECK(send_byte(p.b));
  r = poller.wait(events);
  CHECK(r && r->count == 1 && !r->deadline_expired);
  CHECK(events[0].tag == 1 && events[0].fd == p.a && events[0].readable && !events[0].writable);

  // Only a deadline, nothing watched.
  posix::Poller empty;
  empty.set_deadline(os::now_ns() + 20 * MS);
  r = empty.wait(events);
  CHECK(r && r->count == 0 && r->deadline_expired);
  empty.free(h);

  poller.free(h);
  p.close();
}

static std::atomic<u32> g_signals{0};

TEST(posix_poll_signal_does_not_end_the_wait) {
  // A handler installed without SA_RESTART makes poll() fail with EINTR.
  struct sigaction action {};
  struct sigaction previous {};
  action.sa_handler = [](int) { g_signals.fetch_add(1); };
  sigemptyset(&action.sa_mask);
  action.sa_flags = 0;
  CHECK(sigaction(SIGUSR1, &action, &previous) == 0);

  struct Ctx {
    pthread_t target;
  } ctx{pthread_self()};
  os::Thread sender = *os::Thread::start(
      "oat-signal",
      [](void* c) -> i32 {
        for (u32 i = 0; i < 3; ++i) {
          os::sleep_ns(40 * MS);
          pthread_kill(static_cast<Ctx*>(c)->target, SIGUSR1);
        }
        return 0;
      },
      &ctx);

  Allocator h = heap();
  Pair p = Pair::make();
  posix::Poller poller;
  CHECK(poller.watch(p.a, posix::Interest::Read, 1, h).has_value());
  posix::Event events[4];
  u64 start = os::now_ns();
  poller.set_deadline(start + 400 * MS);
  Result<posix::WaitResult> r = poller.wait(events);
  u64 waited = os::now_ns() - start;
  sender.join();
  CHECK(r && r->count == 0 && r->deadline_expired);
  CHECK(waited >= 400 * MS);
  CHECK(g_signals.load() == 3);

  poller.free(h);
  p.close();
  sigaction(SIGUSR1, &previous, nullptr);
}

TEST(posix_poll_third_party_descriptor_is_left_alone) {
  Allocator h = heap();
  Pair p = Pair::make();
  int fl = fcntl(p.a, F_GETFL);
  int fd_flags = fcntl(p.a, F_GETFD);
  CHECK((fl & O_NONBLOCK) == 0); // blocking, as the other library made it

  posix::Poller poller;
  CHECK(poller.watch(p.a, posix::Interest::Read, 42, h).has_value());
  posix::Event events[4];
  poller.set_deadline(os::now_ns() + 30 * MS);
  Result<posix::WaitResult> r = poller.wait(events);
  CHECK(r && r->count == 0 && r->deadline_expired); // nothing to read yet
  poller.clear_deadline();

  CHECK(send_byte(p.b));
  r = poller.wait(events);
  CHECK(r && r->count == 1 && events[0].tag == 42 && events[0].readable);

  // Interest is the caller's: switch to write, then to nothing.
  CHECK(poller.modify(p.a, posix::Interest::Write).has_value());
  r = poller.wait(events);
  CHECK(r && r->count == 1 && events[0].writable && !events[0].readable);
  CHECK(poller.modify(p.a, posix::Interest::None).has_value());
  poller.set_deadline(os::now_ns() + 30 * MS);
  r = poller.wait(events);
  CHECK(r && r->count == 0 && r->deadline_expired);
  CHECK(poller.modify(p.a, posix::Interest::ReadWrite).has_value());
  poller.clear_deadline();
  r = poller.wait(events);
  CHECK(r && r->count == 1 && events[0].readable && events[0].writable);
  CHECK(poller.unwatch(p.a).has_value());

  // Still open, still blocking, still the byte unread: the poller touched nothing.
  CHECK(fcntl(p.a, F_GETFL) == fl);
  CHECK(fcntl(p.a, F_GETFD) == fd_flags);
  char c = 0;
  CHECK(::read(p.a, &c, 1) == 1 && c == 'x');

  CHECK(poller.modify(p.a, posix::Interest::Read).error() == Error::NotFound);
  CHECK(poller.unwatch(p.a).error() == Error::NotFound);
  poller.free(h);
  p.close();
}

TEST(posix_poll_watch_twice_is_already_exists) {
  Allocator h = heap();
  Pair p = Pair::make();
  posix::Poller poller;
  CHECK(poller.watch(p.a, posix::Interest::Read, 1, h).has_value());
  CHECK(poller.watch(p.a, posix::Interest::Write, 2, h).error() == Error::AlreadyExists);
  CHECK(poller.watches.len == 1);
  CHECK(poller.watch(-1, posix::Interest::Read, 3, h).error() == Error::InvalidArgument);
  CHECK(poller.unwatch(p.a).has_value());
  CHECK(poller.watch(p.a, posix::Interest::Write, 2, h).has_value()); // fine once unwatched
  poller.free(h);
  p.close();
}

TEST(posix_poll_hangup) {
  Allocator h = heap();
  Pair p = Pair::make();
  posix::Poller poller;
  CHECK(poller.watch(p.a, posix::Interest::Read, 5, h).has_value());
  CHECK(send_byte(p.b));
  ::close(p.b);
  p.b = -1;
  posix::Event events[4];
  Result<posix::WaitResult> r = poller.wait(events);
  CHECK(r && r->count == 1);
  CHECK(events[0].hangup && events[0].readable && events[0].tag == 5);
  CHECK(fcntl(p.a, F_SETFL, fcntl(p.a, F_GETFL) | O_NONBLOCK) == 0);
  u8 buf[4];
  CHECK(*posix::read(p.a, buf) == 1); // drain, then the end
  CHECK(posix::read(p.a, buf).error() == Error::EndOfStream);
  CHECK(poller.unwatch(p.a).has_value());
  poller.free(h);
  p.close();
}

TEST(posix_poll_unwatch_while_handling_events) {
  Allocator h = heap();
  Pair pairs[4];
  posix::Poller poller;
  for (u32 i = 0; i < 4; ++i) {
    pairs[i] = Pair::make();
    CHECK(poller.watch(pairs[i].a, posix::Interest::Read, 100 + i, h).has_value());
    CHECK(send_byte(pairs[i].b));
  }
  posix::Event events[8];
  Result<posix::WaitResult> r = poller.wait(events);
  CHECK(r && r->count == 4);
  if (!r || r->count != 4) return;

  // Handling the first event closes every other connection: unwatch, close,
  // and remember the tags so their events in this batch are skipped.
  bool closed[4] = {};
  u32 handled = 0;
  for (u32 i = 0; i < r->count; ++i) {
    u32 which = static_cast<u32>(events[i].tag - 100);
    if (closed[which]) continue;
    ++handled;
    if (i == 0) {
      for (u32 k = 0; k < 4; ++k) {
        if (k == which) continue;
        CHECK(poller.unwatch(pairs[k].a).has_value());
        pairs[k].close();
        closed[k] = true;
      }
      // Watching something new in the middle is fine too.
      CHECK(poller.watch(pairs[which].b, posix::Interest::Write, 999, h).has_value());
    }
  }
  CHECK(handled == 1);
  CHECK(poller.watches.len == 2);

  r = poller.wait(events);
  CHECK(r && r->count == 2); // the kept one is still readable, the new one writable
  for (u32 i = 0; r && i < r->count; ++i)
    CHECK(events[i].tag == 999 || !closed[events[i].tag - 100]);

  poller.free(h);
  for (Pair& p : pairs) p.close();
}

TEST(posix_poll_more_ready_than_room) {
  // Level-triggered: whatever does not fit is reported by the next wait, and
  // every ready descriptor gets its turn.
  Allocator h = heap();
  Pair pairs[3];
  posix::Poller poller;
  for (u32 i = 0; i < 3; ++i) {
    pairs[i] = Pair::make();
    CHECK(poller.watch(pairs[i].a, posix::Interest::Read, i, h).has_value());
    CHECK(send_byte(pairs[i].b));
  }
  posix::Event one[1];
  bool seen[3] = {};
  for (u32 round = 0; round < 3; ++round) {
    Result<posix::WaitResult> r = poller.wait(one);
    CHECK(r && r->count == 1);
    if (r && r->count == 1 && one[0].tag < 3) seen[one[0].tag] = true;
  }
  CHECK(seen[0] && seen[1] && seen[2]);
  poller.free(h);
  for (Pair& p : pairs) p.close();
}

#if OAT_DEBUG
TEST(posix_poll_closed_while_watched_asserts) {
  Allocator h = heap();
  Pair p = Pair::make();
  posix::Poller poller;
  CHECK(poller.watch(p.a, posix::Interest::Read, 1, h).has_value());
  ::close(p.a);
  posix::Event events[1];
  CHECK_ASSERTS((void)poller.wait(events));
  poller.free(h);
  p.a = -1;
  p.close();
}
#endif
