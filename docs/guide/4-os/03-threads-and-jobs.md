# Threads and jobs

Start a thread, protect what two threads share, and spread a loop over every core with the job system.

A thread is a second line of execution inside the same program: it runs a function of yours while `main` carries on, and both see the same memory. A processor has several cores, and each core runs one thread at a time, so four threads on four cores do four things at once. This chapter assumes you have read [Choosing a backend](01-backends.md), and that you know what a function pointer is: the address of a function, passed around like any other value.

## Two threads, one counter

```cmake file=os-jobs/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(os_jobs LANGUAGES CXX)

include(FetchContent)
if(WIN32)
  set(OAT_BUILD_OS ON)
else()
  set(OAT_BUILD_OS OFF)
  set(OAT_BUILD_POSIX ON)
endif()
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(os-jobs src/main.cpp)
oat_use(os-jobs os LINT src)
```

```cpp file=os-jobs/src/main.cpp
using namespace oat;

struct Tally {
  os::Mutex lock;
  u32 count = 0;
};

// What each thread runs. `ctx` is the pointer that start() was given.
static i32 count_up(void* ctx) {
  Tally* tally = static_cast<Tally*>(ctx);
  for (u32 i = 0; i < 100000; ++i) {
    os::MutexLock hold(tally->lock);   // unlocked at the closing brace
    tally->count += 1;
  }
  return 0;
}

int main() {
  Tally tally;
  tally.lock = os::Mutex::create();
  OAT_DEFER(tally.lock.destroy());

  Result<os::Thread> a = os::Thread::start("count-a", count_up, &tally);
  Result<os::Thread> b = os::Thread::start("count-b", count_up, &tally);
  if (a) a->join();
  if (b) b->join();

  print("two threads counted to %u\n", tally.count);
  return 0;
}
```

```console run=os-jobs
$ ./build/os-jobs
two threads counted to 200000
```

`os::Thread::start(name, fn, ctx)` starts a thread that calls `fn(ctx)`. The name is what a debugger shows. `join()` waits for the thread to finish and returns what its function returned; every thread that started must be joined exactly once.

The function given to `start`, here `count_up`, is a plain function, and the context is a `void*`, here the address of a `Tally` that both threads share. `tally->count += 1` is three steps (read, add, write), and two threads doing them at once lose counts. A `Mutex` is a lock only one thread can hold: `MutexLock` takes it and gives it back at the end of the block, so the three steps happen whole. Take the `MutexLock` line out and the program prints a different, smaller number on each run.

> [!WARNING]
> Never lock a `Mutex` the thread already holds. oat does not promise what happens then. With the `posix` backend on Linux the thread waits for itself, for ever.

## Callbacks

Every callback in oat is a pair: a function pointer and a `void* ctx`. A lambda, which is a function written in place where it is used, works only if it captures nothing, because only then is it a plain function. One that captures a local variable is refused:

```cpp fails="Thread::Fn"
u32 total = 0;
auto add = [&](void*) -> i32 { total += 1; return 0; };   // captures `total`
Result<os::Thread> t = os::Thread::start("adder", add, nullptr);
```

GCC words the error `cannot convert 'main()::<lambda(void*)>' to 'oat::os::Thread::Fn' {aka 'int (*)(void*)'}`. Pass `&total` as the context and cast it back inside, as `count_up` does. What the context points at must outlive the thread, which `join` before the end of the scope guarantees.

## Other ways to wait and to share

| Type | What it is for |
| --- | --- |
| `os::Mutex`, `os::MutexLock` | One thread at a time in a section of code. |
| `os::CondVar` | Sleep until another thread says something changed. |
| `os::Semaphore` | A counter that threads wait on: `signal()` adds one, `wait()` takes one or sleeps. |
| `Atomic<T>` | One number shared without a lock: `load`, `store`, `fetch_add`. |

Like a `Mutex`, a `CondVar` is made with `create()` and a `Semaphore` with `create(initial_value)`, and both are released with `destroy()`. A `CondVar` always goes with a mutex and a condition, and the wait sits in a loop, because a wait can return when nothing has changed:

```cpp decl
struct Mailbox {
  os::Mutex lock;
  os::CondVar arrived;
  u32 letters = 0;
};

static void take_one(Mailbox& box) {
  os::MutexLock hold(box.lock);
  while (box.letters == 0) box.arrived.wait(box.lock);   // unlocks while asleep
  box.letters -= 1;
}

static void put_one(Mailbox& box) {
  os::MutexLock hold(box.lock);
  box.letters += 1;
  box.arrived.signal();   // wake one waiter
}
```

For a lone counter or flag, `Atomic<u32>` is enough: `hits.fetch_add(1)` from any number of threads loses nothing.

## Jobs: threads you do not start yourself

Starting a thread for every task is slow and easy to get wrong. A `JobSystem` starts a few threads once, the workers, and gives them work from a queue. A job is a callback like the one a thread runs: a function pointer and a `void*` context.

![A queue of six jobs on the left, three workers and the main thread on the right. The jobs are submitted, each worker takes one from the front of the queue, the main thread calls wait and runs a job itself instead of sleeping, and when the queue is empty and every job has finished, wait returns.](../../images/guide/os-jobs.svg "One queue, a few workers. A thread that waits for jobs runs them too.")

The most common use needs no queue handling at all. `parallel_for(count, batch, fn, ctx)` cuts the range `0 .. count` into batches and calls `fn(ctx, begin, end)` for each, on the workers and on the calling thread, and returns when all of it is done. Replace `main.cpp` with this:

```cpp file=os-jobs/src/main.cpp
using namespace oat;

// A slow function of one number, standing in for real work.
static u8 terrain(u32 i) {
  u64 v = i;
  for (u32 round = 0; round < 16; ++round) v = hash_u64(v);
  return static_cast<u8>(v % 256);
}

// Fills heights[begin .. end). No other batch touches these slots.
static void fill(void* ctx, u32 begin, u32 end) {
  Array<u8>& heights = *static_cast<Array<u8>*>(ctx);
  for (u32 i = begin; i < end; ++i) heights[i] = terrain(i);
}

static u32 checksum(const Array<u8>& heights) {
  u32 sum = 0;
  for (u8 v : heights) sum += v;
  return sum;
}

int main(int argc, char**) {
  Allocator h = heap();
  const u32 count = 4000000;
  Array<u8> heights;
  OAT_DEFER(heights.free(h));
  heights.resize(count, h);

  u64 start = os::now_ns();
  fill(&heights, 0, count);                         // one thread, one batch
  u32 one_ms = static_cast<u32>((os::now_ns() - start) / 1000000);
  print("one thread:  checksum %u\n", checksum(heights));

  os::JobSystem jobs;
  jobs.start();                                     // a worker per core, less one
  OAT_DEFER(jobs.stop());
  heights.clear();
  heights.resize(count, h);                         // zeros again

  start = os::now_ns();
  jobs.parallel_for(count, 4096, fill, &heights);   // batches of 4,096
  u32 all_ms = static_cast<u32>((os::now_ns() - start) / 1000000);
  print("all threads: checksum %u\n", checksum(heights));

  u32 threads = jobs.workers.len + 1;   // the workers, and this one
  if (argc > 1) {
    print("%u ms on one thread, %u ms on %u\n", one_ms, all_ms, threads);
  }
  return 0;
}
```

```console run=os-jobs
$ ./build/os-jobs
one thread:  checksum 510031896
all threads: checksum 510031896
```

Both ways give the same answer. With an argument the program also says how long each took. This is the output on a four-core machine:

```console
$ ./build/os-jobs time
one thread:  checksum 510031896
all threads: checksum 510031896
511 ms on one thread, 120 ms on 4
```

There is no mutex in `fill`, and it needs none: every index belongs to exactly one batch, so no two threads write the same slot. In any parallel loop, batches may read shared data, each slot must be written by one batch only, and totals are added up after `parallel_for` returns.

The batch size is how much one thread takes at a time. If it is too small, the threads spend their time fetching batches; if it is too large, one slow batch leaves the others idle. Start with a batch that takes well under a millisecond, then measure.

## Separate jobs

For work that is not a loop, `submit` a job. A `JobGroup` counts the jobs submitted with it, and `wait()` returns when they have all finished:

```cpp decl
struct Level {
  const char* name;
  u32 tiles = 0;
};

static void load_level(void* ctx) {
  Level* level = static_cast<Level*>(ctx);
  level->tiles = 64 * 64;   // read and decode a file here
}

static void load_all(os::JobSystem& jobs, Span<Level> levels) {
  os::JobGroup group;
  for (Level& level : levels) jobs.submit(load_level, &level, &group);
  group.wait();   // runs queued jobs on this thread while it waits
}
```

The context must stay valid until the job has run. The `JobGroup` must stay where it is until `wait()` returns. The `JobSystem` must not be moved or copied between `start()` and `stop()`, because the workers hold a pointer to it. `stop()` lets the workers finish whatever is still queued and then joins them; call it before the program ends.

A job may itself call `parallel_for` or wait for a group: the waiting thread runs queued jobs in the meantime, each on top of the last on its stack. A few levels, such as `parallel_for` inside a job, are fine; do not build unbounded chains of jobs that wait on jobs.

## Memory inside a job

`heap()` is safe to use from any thread. An `Arena` is not: it belongs to the thread that created it, and a debug build asserts if another thread touches it. A job therefore cannot use the frame arena of the main thread, and asks for its own:

```cpp decl
static void build_path(void*) {
  ArenaScope scope(os::scratch_arena());   // released at the closing brace
  Allocator temp = os::scratch_arena().allocator();
  Array<u32> open;
  for (u32 i = 0; i < 500; ++i) open.push(i, temp);
}
```

`os::scratch_arena()` is an arena per thread, created the first time that thread asks. The `ArenaScope` gives back everything the job allocated, so the next job on that worker starts clean. The arena itself keeps its block. Workers free theirs in `stop()`. A thread of your own that used one frees it with `os::free_scratch_arena()`. That includes `main`, which runs jobs while it waits: without the call, `heap_stats()` shows one block still allocated at exit.

| | Safe from several threads at once |
| --- | --- |
| `heap()` | yes |
| `Arena` | no: one thread. Use `os::scratch_arena()` in jobs. |
| `Array`, `Map`, `Pool`, `StrBuf`, `StrTable` | no. Reading from several threads is fine while nobody writes. |
| `JobSystem::submit`, `parallel_for` | yes, including from inside a job |

## When not to use threads

Do not use threads for work that is already fast. Waking a worker and handing it a batch has a cost of its own, so a loop over a few hundred small items is quicker on one thread. Threads also make bugs that depend on timing and may not show up on every run. Reach for `parallel_for` when you have measured one loop taking milliseconds, with `os::now_ns()` as above or with a profiler, and keep everything else on one thread.

## In short

| You want | Write |
| --- | --- |
| A thread | `os::Thread::start("name", fn, ctx)`, then `join()` exactly once |
| One thread at a time in a block | `os::MutexLock hold(mutex);` |
| To sleep until something changes | `while (!ready) cond.wait(mutex);` |
| A shared counter | `Atomic<u32>` and `fetch_add(1)` |
| A loop on every core | `jobs.parallel_for(count, batch, fn, ctx)` |
| Separate tasks | `jobs.submit(fn, ctx, &group)`, then `group.wait()` |
| Temporary memory in a job | `ArenaScope scope(os::scratch_arena());` |

---

Next: [Hot reload](04-hot-reload.md)
