#include "posix_internal.h"

#include <cerrno>
#include <climits>
#include <poll.h>

namespace oat::posix {

static pollfd* poll_slots(Poller& p) { return static_cast<pollfd*>(p.pollfds); }

static i32 find_watch(const Poller& p, int fd) {
  for (u32 i = 0; i < p.watches.len; ++i)
    if (p.watches[i].fd == fd) return static_cast<i32>(i);
  return -1;
}

static short poll_events(Interest interest) {
  short events = 0;
  if (static_cast<u8>(interest) & static_cast<u8>(Interest::Read)) {
    events |= POLLIN;
#if defined(POLLRDHUP)
    events |= POLLRDHUP; // Linux reports a peer's FIN on TCP only this way
#endif
  }
  if (static_cast<u8>(interest) & static_cast<u8>(Interest::Write)) events |= POLLOUT;
  return events;
}

Result<void> Poller::watch(int fd, Interest interest, u64 tag, Allocator& a) {
  if (fd < 0) return os::detail::fail(Error::InvalidArgument, "not a descriptor");
  if (find_watch(*this, fd) >= 0) return os::detail::fail(Error::AlreadyExists, "already watched");
  watches.push(Watch{fd, interest, tag}, a);
  if (pollfds_cap < watches.cap) {
    // Nothing in the old array needs keeping: wait() fills it afresh.
    if (pollfds) a.free(pollfds, sizeof(pollfd) * pollfds_cap);
    pollfds = a.alloc(sizeof(pollfd) * watches.cap, alignof(pollfd));
    pollfds_cap = watches.cap;
  }
  return {};
}

Result<void> Poller::modify(int fd, Interest interest) {
  i32 i = find_watch(*this, fd);
  if (i < 0) return os::detail::fail(Error::NotFound, "not watched");
  watches[static_cast<u32>(i)].interest = interest;
  return {};
}

Result<void> Poller::unwatch(int fd) {
  i32 i = find_watch(*this, fd);
  if (i < 0) return os::detail::fail(Error::NotFound, "not watched");
  watches.remove_swap(static_cast<u32>(i));
  return {};
}

void Poller::set_deadline(u64 ns) {
  deadline_ns = ns;
  has_deadline = true;
}

void Poller::clear_deadline() { has_deadline = false; }

Result<WaitResult> Poller::wait(Span<Event> out) {
  OAT_ASSERT_MSG(watches.len > 0 || has_deadline, "Poller::wait with nothing to wait for");
  u32 n = watches.len;
  pollfd* slots = poll_slots(*this);
  for (u32 i = 0; i < n; ++i) {
    slots[i].fd = watches[i].fd;
    slots[i].events = poll_events(watches[i].interest);
    slots[i].revents = 0;
  }

  WaitResult result{0, false};
  for (;;) {
    int timeout = -1;
    if (has_deadline) {
      u64 now = os::now_ns();
      u64 left = deadline_ns > now ? deadline_ns - now : 0;
      u64 ms = (left + 999999) / 1000000; // rounded up: rounding down would spin
      timeout = ms > INT_MAX ? INT_MAX : static_cast<int>(ms);
    }
    int ready = ::poll(slots, static_cast<nfds_t>(n), timeout);
    if (ready < 0) {
      if (errno == EINTR) continue; // the timeout is worked out again
      return os::detail::fail_errno(errno);
    }
    result.deadline_expired = has_deadline && os::now_ns() >= deadline_ns;
    if (ready > 0 || result.deadline_expired) break;
  }

  // Start after the last descriptor reported last time, so that with a small
  // `out` every ready descriptor gets its turn.
  u32 start = resume < n ? resume : 0;
  for (u32 k = 0; k < n && result.count < out.size(); ++k) {
    u32 i = (start + k) % n;
    short revents = slots[i].revents;
    if (!revents) continue;
    OAT_ASSERT_MSG(!(revents & POLLNVAL), "a watched descriptor was closed before unwatch()");
    bool hangup = revents & POLLHUP;
#if defined(POLLRDHUP)
    hangup = hangup || (revents & POLLRDHUP);
#endif
    Event& e = out[result.count++];
    e.tag = watches[i].tag;
    e.fd = slots[i].fd;
    e.hangup = hangup;
    e.readable = hangup || (revents & POLLIN);
    e.writable = revents & POLLOUT;
    e.error = revents & (POLLERR | POLLNVAL);
    resume = i + 1;
  }
  return result;
}

void Poller::free(Allocator& a) {
  if (pollfds) a.free(pollfds, sizeof(pollfd) * pollfds_cap);
  pollfds = nullptr;
  pollfds_cap = 0;
  watches.free(a);
}

} // namespace oat::posix
