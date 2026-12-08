# A TCP server with the posix backend

Write a server that talks to many clients on one thread, with non-blocking sockets and a poll loop.

The `posix` backend has two things the `sdl3` backend does not: TCP sockets and a `Poller` that waits on them. TCP is the internet's way of making a connection between two programs: bytes arrive in the order they were sent, or the connection breaks. This chapter builds an echo server: whatever a client sends comes straight back. It runs on Linux and macOS only, and assumes you have read [Pools and handles](../3-core/07-pools-and-handles.md).

## Sockets that never wait

A socket is one end of a connection, and the system names it with a small integer, a *descriptor*. An ordinary socket is *blocking*: a `read` with nothing to read waits, and the whole thread waits with it. Every socket oat makes is non-blocking: a call does what it can at once and returns. If there is nothing to read, `read` fails with `Error::WouldBlock` and does not wait for the client to type.

A program with non-blocking sockets therefore needs to be told *when* a call will get somewhere, and the `Poller` tells it. You hand the `Poller` descriptors to watch, and `wait()` puts the program to sleep until at least one of them is ready.

![A loop of four steps. The poller waits, asleep, on the listener and two connections. A client sends bytes and wait returns one event: connection 2 is readable. The program reads the bytes and writes them back. It goes back to wait.](../../images/guide/os-event-loop.svg "The only place the program sleeps is `wait()`.")

## The program

Sockets exist only in the `posix` backend, so this build file names `posix`, and there is no `if(WIN32)`:

```cmake file=os-echo/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(os_echo LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
set(OAT_BUILD_POSIX ON)   # sockets are in the posix backend only
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(os-echo src/main.cpp)
oat_use(os-echo posix LINT src)
```

`oat_use(... posix ...)` adds `<oat/posix.h>` and the namespace `oat::posix` on top of `<oat/os.h>`. The server is two files. The first, `src/server.h`, holds the server's state and what it does with one connection:

```cpp file=os-echo/src/server.h
#pragma once
// The echo server's state, and what it does with one connection.

// One connection, and the echo it has not been sent yet.
struct Conn {
  int fd;
  oat::Array<oat::u8> out;   // bytes to send back
  oat::u32 sent;             // how many of them have gone
  oat::u32 total;            // bytes received so far
};

struct Server {
  oat::posix::Poller poller;
  oat::Pool<Conn> conns;
  int listener = -1;
};

// A connection's tag is its Handle, packed into 64 bits. A live Handle never
// has generation 0, so a tag below 2^32 cannot be a connection.
inline oat::u64 tag_of(oat::Handle<Conn> c) {
  return (static_cast<oat::u64>(c.generation) << 32) | c.index;
}
inline oat::Handle<Conn> handle_of(oat::u64 tag) {
  oat::u32 index = static_cast<oat::u32>(tag);
  oat::u32 generation = static_cast<oat::u32>(tag >> 32);
  return oat::Handle<Conn>{index, generation};
}

// Takes every connection that is waiting on the listener.
inline oat::Result<void> accept_waiting(Server& s, oat::Allocator& a) {
  using namespace oat;
  for (;;) {
    Result<posix::Accepted> in = posix::accept(s.listener);
    if (!in && in.error() == Error::WouldBlock) return {};   // nobody else waiting
    if (!in) return err(in.error());
    Handle<Conn> c = s.conns.add(Conn{in->fd, {}, 0, 0}, a);
    OAT_TRY_VOID(s.poller.watch(in->fd, posix::Interest::Read, tag_of(c), a));
    print("server: %s connected\n", in->peer_address);
  }
}

// Sends what the socket will take and keeps the rest for later.
inline oat::Result<void> send_pending(Server& s, Conn& c) {
  using namespace oat;
  while (c.sent < c.out.len) {
    Result<usize> n = posix::write(c.fd, c.out.span().subspan(c.sent));
    if (!n && n.error() == Error::WouldBlock) break;   // the socket is full
    if (!n) return err(n.error());
    c.sent += static_cast<u32>(*n);
  }
  bool owed = c.sent < c.out.len;
  if (!owed) {
    c.out.clear();
    c.sent = 0;
  }
  // Ask about Write only while something is waiting to go.
  return s.poller.modify(c.fd, owed ? posix::Interest::ReadWrite
                                    : posix::Interest::Read);
}

// Reads what has arrived and queues it to go straight back.
inline oat::Result<void> receive(Server& s, Conn& c, oat::Allocator& a) {
  using namespace oat;
  u8 buffer[4096];
  Result<usize> n = posix::read(c.fd, buffer);
  if (!n && n.error() == Error::WouldBlock) return {};
  if (!n) return err(n.error());   // EndOfStream: the other side has closed
  c.out.push_many(Span<const u8>(buffer, *n), a);
  c.total += static_cast<u32>(*n);
  return send_pending(s, c);
}

inline void drop(Server& s, oat::Handle<Conn> handle, oat::Allocator& a) {
  Conn& c = *s.conns.get(handle);
  oat::print("server: connection closed after %u bytes\n", c.total);
  (void)s.poller.unwatch(c.fd);   // 1. stop watching
  oat::posix::close(c.fd);        // 2. close
  c.out.free(a);
  s.conns.remove(handle);         // 3. a later event with this tag finds nothing
}

// Closes everything. Safe on a server that is only half set up.
inline void shut_down(Server& s, oat::Allocator& a) {
  for (auto it = s.conns.begin(); it != s.conns.end(); ++it) {
    drop(s, it.handle(), a);   // removing the current element is allowed
  }
  if (s.listener != -1) {
    (void)s.poller.unwatch(s.listener);
    oat::posix::close(s.listener);
  }
  s.poller.free(a);
  s.conns.free(a);
}
```

The second file, `src/main.cpp`, holds the loop. It also holds a small client that connects to the server from inside the same loop, so that the program can be run on its own:

```cpp file=os-echo/src/main.cpp
#include "server.h"

using namespace oat;

// Tags for the two descriptors that are not connections.
const u64 LISTENER = 0;
const u64 TEST_CLIENT = 1;
const Str TEST_LINE = "hello, oat\n";

// The self-test: a client in the same loop. It sends one line, waits for all
// of it to come back, and closes.
struct TestClient {
  int fd = -1;
  u32 got = 0;
};

static Result<void> test_event(Server& s, TestClient& t, const posix::Event& e) {
  u8 buffer[64];
  if (e.writable) {   // connected: send, then wait for the echo
    const u8* line = reinterpret_cast<const u8*>(TEST_LINE.data());
    OAT_TRY_VOID(posix::write(t.fd, Span<const u8>(line, TEST_LINE.size())));
    OAT_TRY_VOID(s.poller.modify(t.fd, posix::Interest::Read));
  } else if (Result<usize> n = posix::read(t.fd, buffer)) {
    t.got += static_cast<u32>(*n);
  }
  if (t.got == TEST_LINE.size()) {
    print("client: sent %u bytes and got them back\n", t.got);
    OAT_TRY_VOID(s.poller.unwatch(t.fd));
    posix::close(t.fd);
    t.fd = -1;
  }
  return {};
}

static Result<void> serve(u16 port, Allocator& a) {
  Server s;
  OAT_DEFER(shut_down(s, a));   // on every way out of this function
  OAT_TRY(listener, posix::listen_tcp("127.0.0.1", port));
  s.listener = listener;
  OAT_TRY_VOID(s.poller.watch(s.listener, posix::Interest::Read, LISTENER, a));
  OAT_TRY(bound, posix::local_port(s.listener));

  TestClient test;
  bool self_test = port == 0;
  if (self_test) {
    OAT_TRY(fd, posix::connect_tcp("127.0.0.1", bound));
    test.fd = fd;
    OAT_TRY_VOID(s.poller.watch(fd, posix::Interest::Write, TEST_CLIENT, a));
  } else {
    print("listening on 127.0.0.1:%u\n", bound);
  }

  posix::Event events[64];
  while (!self_test || test.fd != -1 || !s.conns.is_empty()) {
    OAT_TRY(ready, s.poller.wait(events));   // sleeps until something is ready
    for (u32 i = 0; i < ready.count; ++i) {
      const posix::Event& e = events[i];
      if (e.tag == LISTENER) {
        OAT_TRY_VOID(accept_waiting(s, a));
      } else if (e.tag == TEST_CLIENT) {
        OAT_TRY_VOID(test_event(s, test, e));
      } else if (Conn* c = s.conns.get(handle_of(e.tag))) {
        Result<void> ok;
        if (e.readable || e.error) ok = receive(s, *c, a);   // a broken one fails here
        if (ok && e.writable) ok = send_pending(s, *c);
        if (!ok) drop(s, handle_of(e.tag), a);
      }
    }
  }
  return {};
}

int main(int argc, char** argv) {
  Allocator h = heap();
  u16 port = 0;   // 0: the system picks a port, and the program tests itself
  if (argc > 1) {
    if (Result<i64> n = parse_int(argv[1])) port = static_cast<u16>(*n);
  }
  Result<void> done = serve(port, h);
  if (!done) {
    Str why = os::last_error_text();
    print("failed: %s (%s)\n", error_name(done.error()), why);
    return 1;
  }
  return 0;
}
```

With no argument `os-echo` listens on a port the system picks, talks to itself and stops:

```console run=os-echo
$ ./build/os-echo
server: 127.0.0.1 connected
client: sent 11 bytes and got them back
server: connection closed after 11 bytes
```

With a port number `os-echo` is a real server and runs until you press Ctrl+C. Start it with `./build/os-echo 7000`, then connect from a second terminal with `nc` (netcat), type two lines, and press Ctrl+C:

```console
$ nc 127.0.0.1 7000
hello
hello
is anyone there?
is anyone there?
```

Each line comes back when you press Enter. The server's terminal shows the client come and go:

```console
$ ./build/os-echo 7000
listening on 127.0.0.1:7000
server: 127.0.0.1 connected
server: connection closed after 23 bytes
```

## Listening and accepting

`posix::listen_tcp(address, port)` makes the socket clients connect to. The address says where on the machine to listen, and it is numeric: `"127.0.0.1"`, the loopback address, takes connections from this machine only, which is right for a first server; an empty string takes them from every network the machine is on. The port is a number from 1 to 65535 that tells one program's connections on a machine from another's, and a client must name the same one. Port `0` asks the system for any free port, and `posix::local_port` reads back which port it got. There is no name lookup: `"localhost"` fails with `InvalidArgument`.

When the listener is readable, a client is waiting. `posix::accept` returns it as a new descriptor, with the client's address, or `WouldBlock` when there are no more. `accept_waiting` loops until it sees `WouldBlock`.

## Reading and writing

`posix::read(fd, buffer)` returns how many bytes it read, which is at least one and can be fewer than the buffer holds. These are the results to handle:

| `read` returns | Meaning | What the server does |
| --- | --- | --- |
| a count | That many bytes arrived. | Queues them to send back. |
| `WouldBlock` | Nothing is waiting. | Nothing; the poller will say when. |
| `EndOfStream` | The client closed, and everything it sent has been read. | Drops the connection. |
| `Io` | The connection broke. | Drops the connection. |

`posix::write(fd, bytes)` sends what fits in the socket's buffer and returns how much that was. It can be less than you asked for, and oat queues nothing: **the rest is yours to keep and send later**. That is what `Conn::out` and `Conn::sent` are for. A server that ignores the count works with a few bytes on one machine, and loses data the first time a client reads slowly.

> [!NOTE]
> Writing to a connection whose other end has gone normally sends the program a signal, `SIGPIPE`, that ends it. `posix::write` never raises it. If another library in your program writes to sockets as well, ignore `SIGPIPE` at start-up.

## Ask for Write only when you owe something

Each watch has an *interest*: `Read`, `Write`, `ReadWrite` or `None`. An `Event` says what the descriptor is ready for:

| Field | Set when |
| --- | --- |
| `readable` | There is something to read, or a client to accept. Also set with `hangup`, so that the reads which follow end in `EndOfStream`. |
| `writable` | A `write` will take at least one byte, or a connection started with `connect_tcp` has finished. |
| `hangup` | The other side has closed. |
| `error` | The descriptor has an error waiting, which the next read or write returns. |

The poller is level-triggered, which means it reports a descriptor on every `wait()` for as long as it *is* ready, not once when it becomes ready. One `read` per event is therefore enough: what is left over is reported again.

A socket is ready for writing nearly all the time. Leave `Write` interest on with nothing to send and `wait()` returns at once, every time. One idle connection watched with `ReadWrite` makes `wait()` return millions of times a second and keeps a whole core busy; watched with `Read`, it does not wake `wait()` until the client sends something. `send_pending` therefore ends by setting the interest: `ReadWrite` while bytes are owed, `Read` otherwise.

## Tags, and closing in the right order

`watch(fd, interest, tag, a)` takes a 64-bit tag of your choosing, and every event for that descriptor carries it back. The server uses the connection's `Handle` as the tag.

`wait()` fills in a batch of events, and they are a snapshot. If handling one event closes another connection, an event for that closed connection may still be sitting later in the batch. Worse, the system reuses descriptor numbers, so the number in the stale event may already belong to a new client. A `Handle` to a removed pool slot stops resolving, so `s.conns.get(...)` returns `nullptr` for the stale event and the loop skips it.

Closing has an order: `unwatch`, then `close`, then forget the connection. Close a descriptor that is still watched and a debug build stops in the next `wait()` that finds it closed:

```console
build/_deps/oat-src/src/os/posix/poll.cpp:98: oat assert failed: a watched
descriptor was closed before unwatch()
```

## Timers in the same loop

A server also does things on a clock: time out an idle client, send a heartbeat. `poller.set_deadline(os::now_ns() + ns)` makes `wait()` return when that moment is reached, with `deadline_expired` set, whether or not anything is ready. The deadline stays until you clear or replace it, so handle it and set the next one:

```cpp decl
static Result<void> tick_every_second(posix::Poller& poller) {
  const u64 second = 1000ull * 1000 * 1000;
  posix::Event events[16];
  poller.set_deadline(os::now_ns() + second);
  for (;;) {
    OAT_TRY(ready, poller.wait(events));
    // ... handle events[0 .. ready.count) ...
    if (ready.deadline_expired) {
      // ... once a second ...
      poller.set_deadline(os::now_ns() + second);
    }
  }
}
```

## When not to use the posix sockets

Do not use the `posix` sockets on Windows, where there is no `posix` backend: use `oat::net` from the [next chapter](06-net.md). Use `oat::net` too for a game client that also opens an SDL3 window. When you need encryption, put a TLS library on top: the poller only hands descriptors to the system and never reads or closes them, so it can watch another library's sockets too. When you need to reach a host by name, resolve the name first with something else; `listen_tcp` and `connect_tcp` take numeric addresses.

## In short

| You want | Write |
| --- | --- |
| A listening socket | `posix::listen_tcp("127.0.0.1", port)`; port `0` for any free one |
| The next client | `posix::accept(listener)` until it says `WouldBlock` |
| To sleep until something is ready | `poller.wait(events)` |
| To know which connection an event is for | the `tag` you gave `watch`: use a `Handle` |
| To send | `posix::write`, keep what did not fit, turn `Write` interest on |
| To stop spinning | turn `Write` interest off when nothing is owed |
| To close | `unwatch`, `close`, remove from the pool, in that order |
| A timer | `poller.set_deadline(os::now_ns() + ns)` |

---

Next: [Networking with SDL3_net](06-net.md)
