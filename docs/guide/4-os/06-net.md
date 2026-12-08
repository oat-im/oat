# Networking with SDL3_net

Connect, listen and send datagrams from a program on the `sdl3` backend, without a call that stalls the frame.

`oat::net` is the network library for programs that use SDL3: games, tools, anything that must also run on Windows. It is a thin layer over SDL3_net and stops at sockets. Reliability, ordering, encryption and game state belong to whatever you build on top. This chapter assumes [Threads and jobs](03-threads-and-jobs.md).

> [!NOTE]
> The code in this chapter is compiled by the guides' checker like every other sample, but not run: the machine that checks the guides has no SDL3. The behaviour described is what [`<oat/net.h>`](../../../include/oat/net.h) documents and oat's own tests exercise.

## Setting it up

`oat::net` needs the `sdl3` backend and one more library, SDL3_net, installed where CMake can find it:

```cmake
set(OAT_BUILD_OS ON)    # the sdl3 backend; this is the default
set(OAT_BUILD_NET ON)   # oat::net; needs SDL3_net
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(game src/main.cpp)
oat_use(game os net LINT src)
```

SDL3_net builds the same way as SDL3 in [Choosing a backend](01-backends.md), from `https://github.com/libsdl-org/SDL_net.git` at the same tag, `release-3.2.0`, and into the same prefix. Add `-DCMAKE_PREFIX_PATH=$HOME/sdl3` to its first `cmake` line so that it finds SDL3. Start the library after the OS layer:

```cpp decl
static Result<void> start_network() {
  OAT_TRY_VOID(os::init());
  OAT_TRY_VOID(net::init());   // net::shutdown() when the program ends
  return {};
}
```

## Nothing waits

A game has about sixteen milliseconds for a frame, and a network call that waits for the other side can take seconds. So every call here returns at once, and "not yet" is an ordinary answer: `Error::WouldBlock`. You try again next frame.

Three calls are the exceptions, and each takes a timeout in milliseconds: `resolve`, `TcpStream::drain` and `wait_for_input`.

## Addresses

`net::resolve("example.com")` turns a host name or a numeric address into a `net::Address`. It asks the system, the system may ask a server on the internet, and the call blocks until the answer comes or the timeout passes (ten seconds by default). Never call it on the thread that draws. Run it as a job:

```cpp decl
struct Lookup {
  const char* host;
  net::Address address;
  Error error = Error::WouldBlock;   // still looking
  Atomic<bool> done{false};
};

static void lookup_job(void* ctx) {
  Lookup* lookup = static_cast<Lookup*>(ctx);
  Result<net::Address> found = net::resolve(lookup->host, 5000);
  if (found) lookup->address = *found;
  else lookup->error = found.error();   // NotFound or Timeout
  lookup->done.store(true);
}
```

Submit it with `jobs.submit(lookup_job, &lookup)` and look at `lookup.done.load()` once a frame.

An `Address` is a counted reference to something SDL3_net owns. It is a plain value like the rest of oat, so copying the struct copies the handle and counts nothing. Call `release()` once when you are done with it, and `retain()` to get a second reference that lives on its own.

## A TCP client

TCP is a connection: bytes arrive in the order they were sent, or the connection breaks. `TcpStream::connect` starts connecting and returns straight away. The stream is not usable until `connect_status()` succeeds:

```cpp decl
struct Client {
  net::TcpStream stream;
  bool connected = false;
  u32 received = 0;
};

// `server` came from net::resolve. The port is the server's.
static Result<void> client_start(Client& c, const net::Address& server) {
  OAT_TRY(stream, net::TcpStream::connect(server, 7000));
  c.stream = stream;
  return {};
}

// Call once a frame. False once the connection has failed or closed.
static bool client_frame(Client& c) {
  if (!c.connected) {
    Result<void> status = c.stream.connect_status();
    if (!status) return status.error() == Error::WouldBlock;   // still connecting
    c.connected = true;
  }
  u8 buffer[1024];
  for (;;) {
    Result<u32> n = c.stream.read(buffer);
    if (!n) return n.error() == Error::WouldBlock;   // nothing more this frame
    c.received += *n;                                // ... or use buffer[0 .. *n)
  }
}
```

`read` gives at least one byte, `WouldBlock` when nothing has arrived, and `Io` when the connection is closed or broken. TCP has no messages, only a stream: one `write` of 100 bytes may arrive as two reads of 60 and 40. If your protocol has messages, give each a length and collect bytes until you have that many.

## Writes are queued

`write` never blocks and never leaves part of what you gave it for you to send again. It hands the system as much as the system will take at once, and what is left goes into a queue inside the stream.

Nothing sends that queue in the background. SDL3_net `release-3.2.0`, the version oat's CI builds, sends it a piece at a time inside your later calls on the stream: `write`, `read`, `pending_writes`, `drain`, and `wait_for_input` with the stream in its list. That is read from SDL3_net's source; `<oat/net.h>` does not spell it out. A program that reads every stream once a frame, as `client_frame` does, keeps the queue moving without doing anything more.

![A stream's queue between your program and the network. write hands bytes to the stream and returns at once; the bytes that have not gone yet wait in the queue and leave as the other side reads. With a slow reader the queue grows without limit, so check pending_writes. close throws the queue away, so call drain first.](../../images/guide/os-net-queue.svg "`write` never waits: what cannot go yet is queued. `pending_writes()` is how full the queue is; `close()` empties it into nowhere.")

Two things follow, and both are yours to handle.

**The queue has no limit.** If a client reads more slowly than you write, everything you write piles up in memory. `pending_writes()` is the number of bytes still queued. Look at it before sending more:

```cpp decl
// False if this client is too far behind to be sent more right now.
static bool send_snapshot(net::TcpStream& stream, Span<const u8> snapshot) {
  const u32 limit = 256 * 1024;
  if (stream.pending_writes() > limit) return false;   // skip, or drop the client
  return stream.write(snapshot).has_value();
}
```

**`close()` throws the queue away.** A last message written just before `close()` may never leave. `drain(timeout_ms)` waits until the queue is empty or the time is up:

```cpp
net::TcpStream stream;   // connected earlier
Span<const u8> goodbye;
(void)stream.write(goodbye);
(void)stream.drain(1000);   // up to a second for it to go
stream.close();
```

## A TCP server

`TcpListener::listen(port)` accepts connections on every network interface of the machine. Pass an address to listen on one only; the loopback address keeps a development server off the network. `accept()` returns the next client, already connected, or `WouldBlock`.

A server with nothing to draw should sleep, not spin. `net::wait_for_input` sleeps until one of a list of sockets has something to read or accept, or a timeout passes:

```cpp decl
static Result<void> echo_server(const Atomic<bool>& running, Allocator& a) {
  OAT_TRY(loopback, net::resolve("127.0.0.1"));
  OAT_DEFER(loopback.release());
  OAT_TRY(listener, net::TcpListener::listen(7000, &loopback));
  OAT_DEFER(listener.close());
  Array<net::TcpStream> clients;
  OAT_DEFER(for (net::TcpStream& c : clients) c.close(); clients.free(a));
  Array<net::Socket> sockets;
  OAT_DEFER(sockets.free(a));

  while (running.load()) {
    sockets.clear();
    sockets.push(listener, a);
    for (net::TcpStream& client : clients) sockets.push(client, a);
    OAT_TRY(ready, net::wait_for_input(sockets.span(), 100));   // at most 100 ms
    if (ready == 0) continue;

    while (Result<net::TcpStream> in = listener.accept()) clients.push(*in, a);
    for (u32 i = 0; i < clients.len;) {
      u8 buffer[4096];
      Result<u32> n = clients[i].read(buffer);
      if (n) (void)clients[i].write(Span<const u8>(buffer, *n));   // echo
      if (n || n.error() == Error::WouldBlock) {
        ++i;
      } else {
        clients[i].close();        // Io: gone
        clients.remove_swap(i);    // the last client takes this place
      }
    }
  }
  return {};
}
```

`wait_for_input` returns how many sockets are ready, not which, so the loop tries each of them.

## UDP

UDP has no connection. A `UdpSocket` sends single packets, called datagrams, to an address and a port, and each one arrives whole or not at all: possibly late, twice, or out of order. Games use it for state that is stale a moment later anyway.

```cpp decl
// Sends every packet back to where it came from.
static void echo_packets(net::UdpSocket& socket) {
  u8 buffer[1200];
  for (;;) {
    Result<net::Datagram> packet = socket.receive(buffer);
    if (!packet) return;   // WouldBlock: none left this frame
    Span<const u8> bytes(buffer, packet->size);
    if (!packet->truncated) (void)socket.send(packet->from, packet->port, bytes);
    packet->from.release();   // every received packet, on every path
  }
}
```

`UdpSocket::bind(port)` makes the socket; port `0` lets the system choose. A datagram can carry up to `net::MAX_DATAGRAM_SIZE` (65,507) bytes, but stay under about 1,200 if it must cross the internet in one piece. A packet larger than your buffer is cut to fit and marked `truncated`.

> [!WARNING]
> Every `Datagram` you receive carries the sender's `Address` in `from`, and it is yours to `release()`. The usual leak is a `continue` that skips a bad packet before the release. In a debug build, `net::live_address_count()` is the number of addresses alive: a number that climbs while the program runs is this bug.

## `oat::net` or posix sockets

| | `oat::net` | `oat::posix` ([last chapter](05-sockets.md)) |
| --- | --- | --- |
| Backend | `sdl3`: Windows, macOS, Linux | `posix`: Linux, macOS |
| Needs | SDL3 and SDL3_net | nothing |
| Host names | `resolve` looks them up | numeric addresses only |
| A write that does not fit | is queued inside the stream | is yours to keep and resend |
| The other side closed | `read` fails with `Io` | `read` fails with `EndOfStream` |
| Waiting | `wait_for_input`: how many are ready | `Poller`: which, and whether to read or write |
| UDP | yes | no |

Use `oat::net` in a game, in anything that needs UDP, and in anything for Windows. For a server that runs only on Linux or macOS, the `posix` backend needs nothing installed, and its poller tells you which connection is ready and for what.

## In short

| You want | Write |
| --- | --- |
| To start | `os::init()`, then `net::init()` |
| An address | `net::resolve(host)` from a job, and `release()` when done |
| To connect | `TcpStream::connect(address, port)`, then `connect_status()` each frame |
| To read | `stream.read(buffer)`: a count, `WouldBlock`, or `Io` |
| To send without flooding | check `stream.pending_writes()`, then `stream.write(bytes)` |
| To close without losing the last write | `drain(ms)`, then `close()` |
| To serve | `TcpListener::listen(port, &address)`, `accept()`, `wait_for_input` |
| Datagrams | `UdpSocket::bind`, `send`, `receive`, and `from.release()` every time |

---

Next: [Terminal UI](../5-tui/README.md)
