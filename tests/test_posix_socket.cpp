#include "test.h"

#include <oat/oat.h>
#include <oat/os.h>
#include <oat/posix.h>

#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace oat;

static const u64 MS = 1000 * 1000;

static Span<const u8> bytes_of(Str s) {
  return Span<const u8>(reinterpret_cast<const u8*>(s.data()), s.size());
}

// Waits up to `timeout_ns` for `fd` to be ready for `interest`.
static posix::Event wait_for(int fd, posix::Interest interest, u64 timeout_ns = 5000 * MS) {
  Allocator h = heap();
  posix::Poller poller;
  posix::Event event{};
  if (poller.watch(fd, interest, 7, h)) {
    poller.set_deadline(os::now_ns() + timeout_ns);
    posix::Event events[1];
    Result<posix::WaitResult> ready = poller.wait(events);
    if (ready && ready->count == 1) event = events[0];
  }
  poller.free(h);
  return event;
}

// Some containers have no IPv6 at all, or no ::1.
static bool has_ipv6() {
  int fd = socket(AF_INET6, SOCK_STREAM, 0);
  if (fd < 0) return false;
  sockaddr_in6 addr{};
  addr.sin6_family = AF_INET6;
  addr.sin6_addr = in6addr_loopback;
  bool ok = bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0;
  ::close(fd);
  return ok;
}

struct Connection {
  int client = -1;
  int server = -1;
  posix::Accepted accepted{};
};

// A connected loopback pair through a listener on `address`, port 0.
static Connection connect_pair(Str listen_address, Str connect_address) {
  Connection c;
  Result<int> listener = posix::listen_tcp(listen_address, 0);
  CHECK(listener.has_value());
  if (!listener) return c;
  Result<u16> port = posix::local_port(*listener);
  CHECK(port && *port != 0);
  Result<int> client = posix::connect_tcp(connect_address, port ? *port : 1);
  CHECK(client.has_value());
  if (client) {
    c.client = *client;
    CHECK(wait_for(*listener, posix::Interest::Read).readable);
    Result<posix::Accepted> accepted = posix::accept(*listener);
    CHECK(accepted.has_value());
    if (accepted) {
      c.accepted = *accepted;
      c.server = accepted->fd;
    }
    CHECK(wait_for(c.client, posix::Interest::Write).writable); // connected
  }
  posix::close(*listener);
  return c;
}

static void close_pair(Connection& c) {
  if (c.client >= 0) posix::close(c.client);
  if (c.server >= 0) posix::close(c.server);
}

// Reads exactly out.size() bytes, waiting as needed.
static bool read_all(int fd, Span<u8> out) {
  usize got = 0;
  while (got < out.size()) {
    Result<usize> n = posix::read(fd, out.subspan(got));
    if (n) {
      got += *n;
    } else if (n.error() != Error::WouldBlock || !wait_for(fd, posix::Interest::Read).readable) {
      return false;
    }
  }
  return true;
}

TEST(posix_socket_accept_and_echo) {
  Connection c = connect_pair("127.0.0.1", "127.0.0.1");
  CHECK(c.client >= 0 && c.server >= 0);
  if (c.client < 0 || c.server < 0) return close_pair(c);
  CHECK(c.accepted.peer() == "127.0.0.1");
  CHECK(c.accepted.peer_port != 0);
  CHECK(posix::set_nodelay(c.client, true).has_value());
  CHECK(posix::set_nodelay(c.server, false).has_value());

  // Accepted sockets are non-blocking and close-on-exec, like the rest.
  CHECK((fcntl(c.server, F_GETFL) & O_NONBLOCK) != 0);
  CHECK((fcntl(c.server, F_GETFD) & FD_CLOEXEC) != 0);
  CHECK((fcntl(c.client, F_GETFL) & O_NONBLOCK) != 0);
  CHECK((fcntl(c.client, F_GETFD) & FD_CLOEXEC) != 0);

  Result<usize> sent = posix::write(c.client, bytes_of("hello, oat"));
  CHECK(sent && *sent == 10);
  u8 buf[10];
  CHECK(read_all(c.server, buf));
  CHECK(Str(reinterpret_cast<char*>(buf), 10) == "hello, oat");

  sent = posix::write(c.server, Span<const u8>(buf, 10)); // echo
  CHECK(sent && *sent == 10);
  u8 back[10];
  CHECK(read_all(c.client, back));
  CHECK(std::memcmp(back, "hello, oat", 10) == 0);
  CHECK(*posix::write(c.client, Span<const u8>()) == 0);
  close_pair(c);
}

TEST(posix_socket_would_block_when_idle) {
  Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
  CHECK(listener.has_value());
  if (!listener) return;
  CHECK(posix::accept(*listener).error() == Error::WouldBlock); // nobody is connecting
  posix::close(*listener);

  Connection c = connect_pair("127.0.0.1", "127.0.0.1");
  if (c.client >= 0 && c.server >= 0) {
    u8 buf[16];
    CHECK(posix::read(c.server, buf).error() == Error::WouldBlock);
    CHECK(posix::read(c.client, buf).error() == Error::WouldBlock);
  }
  close_pair(c);
}

TEST(posix_socket_partial_write_then_writable) {
  Connection c = connect_pair("127.0.0.1", "127.0.0.1");
  if (c.client < 0 || c.server < 0) return close_pair(c);

  // Far more than the send and receive buffers hold between them.
  Allocator h = heap();
  const usize size = 64u * 1024 * 1024;
  u8* big = static_cast<u8*>(h.alloc(size, 1));
  std::memset(big, 'x', size);
  Result<usize> first = posix::write(c.client, Span<const u8>(big, size));
  CHECK(first && *first > 0 && *first < size); // partial
  usize sent = first ? *first : 0;

  // Keep writing until the buffer is full.
  bool blocked = false;
  for (u32 i = 0; i < 10000 && !blocked; ++i) {
    Result<usize> n = posix::write(c.client, Span<const u8>(big, size));
    if (n) sent += *n;
    else blocked = n.error() == Error::WouldBlock;
  }
  CHECK(blocked);

  // The peer drains everything; the sender becomes writable again.
  usize drained = 0;
  while (drained < sent) {
    Result<usize> n = posix::read(c.server, Span<u8>(big, size));
    if (n) drained += *n;
    else if (n.error() != Error::WouldBlock || !wait_for(c.server, posix::Interest::Read).readable)
      break;
  }
  CHECK(drained == sent);
  posix::Event e = wait_for(c.client, posix::Interest::Write);
  CHECK(e.writable && !e.error && !e.hangup);
  CHECK(posix::write(c.client, bytes_of("more")).has_value());
  h.free(big, size);
  close_pair(c);
}

TEST(posix_socket_peer_close_is_hangup_then_end_of_stream) {
  Connection c = connect_pair("127.0.0.1", "127.0.0.1");
  if (c.client < 0 || c.server < 0) return close_pair(c);
  CHECK(*posix::write(c.client, bytes_of("last words")) == 10);
  posix::close(c.client);
  c.client = -1;

  // The data can become readable a moment before the close does; poll is
  // level-triggered, so asking again until the hang-up shows loses nothing.
  posix::Event e = wait_for(c.server, posix::Interest::Read);
  for (u64 start = os::now_ns(); !e.hangup && os::now_ns() - start < 5000 * MS;) {
    os::sleep_ns(MS);
    e = wait_for(c.server, posix::Interest::Read);
  }
  CHECK(e.fd == c.server && e.tag == 7);
  CHECK(e.hangup && e.readable);
  u8 buf[10];
  CHECK(read_all(c.server, buf)); // what was sent before the close still arrives
  CHECK(posix::read(c.server, buf).error() == Error::EndOfStream);
  CHECK(posix::read(c.server, buf).error() == Error::EndOfStream);
  close_pair(c);
}

TEST(posix_socket_write_to_closed_peer_is_io_without_sigpipe) {
  Connection c = connect_pair("127.0.0.1", "127.0.0.1");
  if (c.client < 0 || c.server < 0) return close_pair(c);
  posix::close(c.server);
  c.server = -1;
  // The first write can still succeed; the peer answers it with a reset and
  // a later one fails. Without MSG_NOSIGNAL or SO_NOSIGPIPE, SIGPIPE would
  // end this process here.
  Result<usize> n;
  for (u32 i = 0; i < 500; ++i) {
    n = posix::write(c.client, bytes_of("anyone there?"));
    if (!n && n.error() != Error::WouldBlock) break;
    os::sleep_ns(2 * MS);
  }
  CHECK(!n && n.error() == Error::Io);
  CHECK(!os::last_error_text().empty());
  close_pair(c);
}

TEST(posix_socket_listen_addresses) {
  // IPv4 literal: covered by every test above; check the bound port again.
  Result<int> v4 = posix::listen_tcp("0.0.0.0", 0);
  CHECK(v4.has_value());
  if (v4) {
    CHECK(*posix::local_port(*v4) != 0);
    posix::close(*v4);
  }

  // Empty: dual-stack where the system has IPv6. IPv4 clients get in either way.
  Result<int> any = posix::listen_tcp("", 0);
  CHECK(any.has_value());
  if (any) {
    u16 port = *posix::local_port(*any);
    Result<int> client = posix::connect_tcp("127.0.0.1", port);
    CHECK(client.has_value());
    CHECK(wait_for(*any, posix::Interest::Read).readable);
    Result<posix::Accepted> a = posix::accept(*any);
    CHECK(a && a->peer() == "127.0.0.1"); // not "::ffff:127.0.0.1"
    if (a) posix::close(a->fd);
    if (client) posix::close(*client);
    if (has_ipv6()) {
      client = posix::connect_tcp("::1", port);
      CHECK(client.has_value());
      CHECK(wait_for(*any, posix::Interest::Read).readable);
      a = posix::accept(*any);
      CHECK(a && a->peer() == "::1");
      if (a) posix::close(a->fd);
      if (client) posix::close(*client);
    }
    posix::close(*any);
  }

  if (has_ipv6()) {
    Connection c = connect_pair("::1", "::1");
    CHECK(c.client >= 0 && c.server >= 0);
    CHECK(c.accepted.peer() == "::1");
    if (c.client >= 0 && c.server >= 0) {
      CHECK(*posix::write(c.client, bytes_of("v6")) == 2);
      u8 buf[2];
      CHECK(read_all(c.server, buf) && buf[0] == 'v');
    }
    close_pair(c);
  } else {
    std::printf("  (no IPv6 on this system: IPv6 literals not tested)\n");
  }

  for (const char* bad : {"localhost", "1.2.3", "256.0.0.1", "01.2.3.4", "1.2.3.4.5", "1..3.4",
                          "0x7f.0.0.1", "::g", "127.0.0.1 ", "fe80::1%nope", ":::"}) {
    Result<int> listener = posix::listen_tcp(bad, 0);
    Result<int> client = posix::connect_tcp(bad, 80);
    bool refused = !listener && listener.error() == Error::InvalidArgument && !client &&
                   client.error() == Error::InvalidArgument;
    CHECK(refused);
    if (!refused) std::printf("  accepted as an address: \"%s\"\n", bad);
    if (listener) posix::close(*listener);
    if (client) posix::close(*client);
  }
  CHECK(posix::connect_tcp("", 80).error() == Error::InvalidArgument);
}
