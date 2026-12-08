// oat/os/jobs.h - a small job system: one mutex, one condition variable, one
// queue. Jobs are a function pointer and a context pointer.
#pragma once

/// @header
/// `os::JobSystem` runs jobs on a pool of worker threads, and `os::JobGroup` waits for a set of them. `os::scratch_arena` gives each thread an arena for temporary memory.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/os/jobs.h>`, or `<oat/os.h>` for all of the OS layer |
/// | Source | [`include/oat/os/jobs.h`](../../../include/oat/os/jobs.h) |
/// | Library | `oat::sdl3` or `oat::posix`; `oat::os` names whichever one the build of oat has |
/// | Namespace | `oat::os` |
/// | Guide | [Threads and jobs](../../guide/4-os/03-threads-and-jobs.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::JobSystem`](jobs/JobSystem.md) | A queue of jobs and the worker threads that run them. |
/// | [`os::JobGroup`](jobs/JobGroup.md) | Counts the unfinished jobs submitted with it, so that a thread can wait for them. |
/// | [`os::Job`](jobs/Job.md) | One entry in the queue of a `JobSystem`. |
/// | [`os::JobFn`](jobs/JobFn.md) | The type of the function that a job runs. |
/// | [`os::RangeFn`](jobs/RangeFn.md) | The type of the function that `parallel_for` calls for each batch. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::scratch_arena`](jobs/scratch_arena.md) | Returns the calling thread's arena for temporary allocations. |
/// | [`os::free_scratch_arena`](jobs/free_scratch_arena.md) | Releases the calling thread's scratch arena. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/os/thread.h`](thread.md) | `Thread`, `Mutex` and `CondVar`, which the job system is built on. |
/// | [`oat/memory.h`](../memory.md) | `Arena` and `ArenaScope`. |
/// | [`oat/array.h`](../array.md) | `Array`, the type of the queue. |

#include "../array.h"
#include "../base.h"
#include "../memory.h"
#include "thread.h"

namespace oat::os {

/// @page JobFn  os::JobFn
/// The type of the function that a job runs. [`JobSystem::submit`](JobSystem/submit.md) takes one and a context pointer, and a worker thread later calls the function with that pointer as `ctx`.
///
/// ## Example
///
/// ```cpp decl
/// static void count_up(void* ctx) { ++*static_cast<u32*>(ctx); }
/// ```
///
/// ```cpp
/// os::JobFn fn = count_up;
/// u32 n = 0;
/// fn(&n);
/// OAT_ASSERT(n == 1);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::JobSystem::submit`](JobSystem/submit.md) | Queues a job that calls a `JobFn`. |
/// | [`os::RangeFn`](RangeFn.md) | The function that `parallel_for` calls. |
using JobFn = void (*)(void* ctx);
/// @page RangeFn  os::RangeFn
/// The type of the function that [`JobSystem::parallel_for`](JobSystem/parallel_for.md) calls for each batch. The function handles the items from `begin` up to `end`, not including `end`, and `ctx` is the pointer given to `parallel_for`.
///
/// ## Example
///
/// ```cpp decl
/// static void sum_range(void* ctx, u32 begin, u32 end) {
///   u32* total = static_cast<u32*>(ctx);
///   for (u32 i = begin; i < end; ++i) *total += i;
/// }
/// ```
///
/// ```cpp
/// os::RangeFn fn = sum_range;
/// u32 total = 0;
/// fn(&total, 0, 4);                 // adds 0, 1, 2 and 3
/// OAT_ASSERT(total == 6);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::JobSystem::parallel_for`](JobSystem/parallel_for.md) | Calls a `RangeFn` over a range in batches. |
/// | [`os::JobFn`](JobFn.md) | The function that a single job runs. |
using RangeFn = void (*)(void* ctx, u32 begin, u32 end);

/// @page JobSystem  os::JobSystem
/// A `JobSystem` holds one mutex, one condition variable and one queue of [`Job`](Job.md)s. Worker threads take jobs from the queue in the order in which they were submitted. A job is a function pointer and a context pointer, so submitting one allocates nothing but room in the queue.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Mutex mutex` | Guards the queue, `stopping` and the `pending` count of every group. |
/// | `CondVar wake` | Signalled when a job is queued or a group finishes. |
/// | `Array<Job> queue` | The queue. The jobs still waiting are `queue[queue_head]` to the end. |
/// | `u32 queue_head = 0` | The index of the next job to run. |
/// | `Array<Thread> workers` | The worker threads. |
/// | `bool stopping = false` | Set by `stop`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`start`](JobSystem/start.md) | Starts the worker threads. |
/// | [`stop`](JobSystem/stop.md) | Runs every queued job, joins the workers and releases the system's memory. |
/// | [`submit`](JobSystem/submit.md) | Queues a job. |
/// | [`parallel_for`](JobSystem/parallel_for.md) | Calls a function over a range in batches, on the workers and the calling thread. |
///
/// ## Notes
///
/// Workers hold a pointer to the `JobSystem`. Do not move or copy a `JobSystem` between `start` and `stop`.
///
/// The queue and the worker list are allocated from [`heap()`](../../memory.md). Each worker releases its [scratch arena](scratch_arena.md) when the system stops.
///
/// When the queue is full and jobs at its front have already run, `submit` moves the waiting jobs to the front before it grows the array. A queue that never empties completely therefore reuses its space instead of growing without limit.
///
/// ## Example
///
/// ```cpp decl
/// static void add_one(void* ctx) { ++*static_cast<u32*>(ctx); }
/// ```
///
/// ```cpp
/// os::JobSystem jobs;
/// jobs.start(2);
///
/// u32 counts[4] = {};
/// os::JobGroup group;
/// for (u32 i = 0; i < 4; ++i) jobs.submit(add_one, &counts[i], &group);
/// group.wait();
///
/// OAT_ASSERT(counts[0] == 1 && counts[3] == 1);
/// jobs.stop();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::JobGroup`](JobGroup.md) | Waits for a set of jobs. |
/// | [`os::Thread`](../thread/Thread.md) | The type of each worker. |
struct JobSystem;

/// @page JobGroup  os::JobGroup
/// A `JobGroup` counts the jobs submitted with it that have not finished, so that a thread can wait for them with [`wait`](JobGroup/wait.md). A group must stay at one address until `wait` returns.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `JobSystem* system = nullptr` | The system that the group's jobs were submitted to. `submit` sets it. |
/// | `u32 pending = 0` | The number of unfinished jobs. The system's `mutex` guards it. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`wait`](JobGroup/wait.md) | Returns once every job submitted with the group has finished. |
///
/// ## Notes
///
/// A group belongs to the first system that it is used with. [`submit`](JobSystem/submit.md) asserts that a group is not used with a second system.
///
/// ## Example
///
/// ```cpp decl
/// static void set_flag(void* ctx) { *static_cast<bool*>(ctx) = true; }
/// ```
///
/// ```cpp
/// os::JobSystem jobs;
/// jobs.start(2);
///
/// bool a = false, b = false;
/// os::JobGroup group;
/// jobs.submit(set_flag, &a, &group);
/// jobs.submit(set_flag, &b, &group);
/// group.wait();
/// OAT_ASSERT(a && b && group.pending == 0);
///
/// jobs.stop();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::JobSystem::submit`](JobSystem/submit.md) | Adds a job to a group. |
/// | [`os::JobSystem`](JobSystem.md) | The system that runs the group's jobs. |
struct JobGroup {
  JobSystem* system = nullptr;
  u32 pending = 0; // guarded by the system's mutex

  /// @page JobGroup/wait  os::JobGroup::wait
  /// Returns once every job submitted with this group has finished. While the group has unfinished jobs, the calling thread takes jobs from the system's queue and runs them, and it sleeps only when the queue is empty. The jobs that it runs may belong to any group or to none.
  ///
  /// `wait` returns at once if no job was ever submitted with the group.
  ///
  /// ## Notes
  ///
  /// Because the calling thread runs jobs while it waits, a job may call `wait` too, and a job may call [`parallel_for`](../JobSystem/parallel_for.md).
  ///
  /// Each job that `wait` runs uses the stack of the thread that waits. A job run from `wait` can itself wait and run another job that waits, and each level uses more of that stack. A few levels are fine, as with `parallel_for` inside a job. Do not build chains of jobs that wait on jobs without a limit.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Halves {
  ///   os::JobSystem* jobs;
  ///   u32 values[2];
  /// };
  ///
  /// static void fill_one(void* ctx) { *static_cast<u32*>(ctx) = 7; }
  ///
  /// static void fill_both(void* ctx) {
  ///   Halves* h = static_cast<Halves*>(ctx);
  ///   os::JobGroup inner;
  ///   h->jobs->submit(fill_one, &h->values[0], &inner);
  ///   h->jobs->submit(fill_one, &h->values[1], &inner);
  ///   inner.wait();                   // waits inside a job
  /// }
  /// ```
  ///
  /// ```cpp
  /// os::JobSystem jobs;
  /// jobs.start(1);
  ///
  /// Halves halves{&jobs, {0, 0}};
  /// os::JobGroup outer;
  /// jobs.submit(fill_both, &halves, &outer);
  /// outer.wait();
  /// OAT_ASSERT(halves.values[0] == 7 && halves.values[1] == 7);
  ///
  /// jobs.stop();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`os::JobSystem::submit`](../JobSystem/submit.md) | Submits a job with a group. |
  /// | [`os::JobSystem::parallel_for`](../JobSystem/parallel_for.md) | Waits for its batches with a group. |
  void wait();
};

/// @page Job  os::Job
/// A `Job` is one entry in the queue of a [`JobSystem`](JobSystem.md). [`submit`](JobSystem/submit.md) makes it, and the thread that takes it from the queue calls `fn(ctx)`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `JobFn fn` | The function to call. |
/// | `void* ctx` | The argument for `fn`. |
/// | `JobGroup* group` | The group that counts the job, or `nullptr`. |
///
/// ## Example
///
/// ```cpp decl
/// static void mark_done(void* ctx) { *static_cast<bool*>(ctx) = true; }
/// ```
///
/// ```cpp
/// bool done = false;
/// os::Job job{mark_done, &done, nullptr};
/// job.fn(job.ctx);
/// OAT_ASSERT(done);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::JobSystem::submit`](JobSystem/submit.md) | Puts a `Job` in the queue. |
/// | [`os::JobFn`](JobFn.md) | The type of `fn`. |
struct Job {
  JobFn fn;
  void* ctx;
  JobGroup* group;
};

// Workers hold a pointer to the JobSystem: do not move or copy it between
// start() and stop().
struct JobSystem {
  Mutex mutex;
  CondVar wake;       // signalled when a job is queued or a group finishes
  Array<Job> queue;   // pending jobs are queue[queue_head .. queue.len)
  u32 queue_head = 0;
  Array<Thread> workers;
  bool stopping = false;

  /// @page JobSystem/start  os::JobSystem::start
  /// Creates the system's mutex and condition variable and starts `worker_count` worker threads, each named `oat-worker`. The worker list is allocated from [`heap()`](../../../memory.md).
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `worker_count` | The number of workers. When it is 0, `start` starts one worker per core minus one for the calling thread, and at least one worker. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that the system has no workers, which means that it is not started already.
  ///
  /// Checks that every worker thread starts.
  ///
  /// ## Notes
  ///
  /// A system that has been stopped with [`stop`](stop.md) may be started again.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::JobSystem jobs;
  /// jobs.start(3);
  /// OAT_ASSERT(jobs.workers.len == 3);
  /// jobs.stop();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`stop`](stop.md) | Joins the workers that `start` started. |
  /// | [`os::core_count`](../../thread.md) | The number of cores that a `worker_count` of 0 uses. |
  void start(u32 worker_count = 0);
  /// @page JobSystem/stop  os::JobSystem::stop
  /// Sets `stopping`, wakes every worker, and waits until the workers have run every job still in the queue and returned. Then `stop` joins the workers, frees the queue and the worker list, and destroys the mutex and the condition variable.
  ///
  /// Each worker releases its [scratch arena](../scratch_arena.md) before it returns.
  ///
  /// ## Notes
  ///
  /// `stop` does nothing if `start` was never called, or if the system is stopped already.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// static void note_ran(void* ctx) { *static_cast<bool*>(ctx) = true; }
  /// ```
  ///
  /// ```cpp
  /// os::JobSystem jobs;
  /// jobs.start(1);
  ///
  /// bool ran = false;
  /// jobs.submit(note_ran, &ran);
  /// jobs.stop();                      // runs the queued job first
  /// OAT_ASSERT(ran);
  /// OAT_ASSERT(jobs.workers.len == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`start`](start.md) | Starts the workers. |
  /// | [`submit`](submit.md) | Asserts when called after `stop`. |
  void stop();

  /// @page JobSystem/submit  os::JobSystem::submit
  /// Queues a job that calls `fn(ctx)` and wakes one waiting thread to run it. The thread that runs the job is a worker, or a thread that is waiting in [`JobGroup::wait`](../JobGroup/wait.md).
  ///
  /// If `group` is given, `submit` adds one to the group's count of unfinished jobs and records the system in the group, so that `group->wait()` waits for the job.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `fn` | The function that the job calls. |
  /// | `ctx` | The argument for `fn`. The memory that `ctx` points to must stay valid until the job has run. |
  /// | `group` | The group that counts the job, or `nullptr`. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `stop` has not been called.
  ///
  /// Asserts that `group` has not been used with a different `JobSystem`.
  ///
  /// ## Notes
  ///
  /// The queue grows from [`heap()`](../../../memory.md) when it is full.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// static void double_it(void* ctx) { *static_cast<u32*>(ctx) *= 2; }
  /// ```
  ///
  /// ```cpp
  /// os::JobSystem jobs;
  /// jobs.start(1);
  ///
  /// u32 value = 21;
  /// os::JobGroup group;
  /// jobs.submit(double_it, &value, &group);
  /// group.wait();
  /// OAT_ASSERT(value == 42);
  ///
  /// jobs.stop();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`os::JobGroup::wait`](../JobGroup/wait.md) | Waits for the jobs submitted with a group. |
  /// | [`parallel_for`](parallel_for.md) | Submits the jobs for a range and waits for them. |
  void submit(JobFn fn, void* ctx, JobGroup* group = nullptr);

  /// @page JobSystem/parallel_for  os::JobSystem::parallel_for
  /// Calls `fn(ctx, begin, end)` over the items `[0, count)` in batches of `batch` items, on the workers and on the calling thread, and returns when every batch is done. The last batch may hold fewer than `batch` items.
  ///
  /// Each thread that takes part claims the next batch from a shared counter, so which thread runs a batch, and in which order the batches run, is not fixed. `parallel_for` queues one job for each worker that it uses, at most one fewer than the number of batches, and allocates nothing for each batch.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `count` | The number of items. When it is 0, `parallel_for` returns at once. |
  /// | `batch` | The number of items in each call of `fn`. A `batch` of 0 counts as 1. |
  /// | `fn` | The function to call for each batch. |
  /// | `ctx` | The argument for `fn`. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `stop` has not been called, as [`submit`](submit.md) does.
  ///
  /// ## Notes
  ///
  /// `parallel_for` may be called from inside a job. The calling thread waits with [`JobGroup::wait`](../JobGroup/wait.md), so it runs other queued jobs while it waits.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// static void square_range(void* ctx, u32 begin, u32 end) {
  ///   u32* values = static_cast<u32*>(ctx);
  ///   for (u32 i = begin; i < end; ++i) values[i] = i * i;
  /// }
  /// ```
  ///
  /// ```cpp
  /// os::JobSystem jobs;
  /// jobs.start();
  ///
  /// u32 values[1000];
  /// jobs.parallel_for(1000, 64, square_range, values);
  /// OAT_ASSERT(values[999] == 999 * 999);
  ///
  /// jobs.stop();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`os::RangeFn`](../RangeFn.md) | The type of `fn`. |
  /// | [`submit`](submit.md) | Queues a single job. |
  void parallel_for(u32 count, u32 batch, RangeFn fn, void* ctx);
};

/// @page scratch_arena  os::scratch_arena
/// Returns the calling thread's arena for temporary allocations. Each thread has its own arena, made on the first call on that thread with blocks of 256 KiB from [`heap()`](../../memory.md).
///
/// ## Return value
///
/// A reference to the calling thread's [`Arena`](../../memory/Arena.md).
///
/// ## Notes
///
/// Use the scratch arena through an [`ArenaScope`](../../memory/ArenaScope.md), which gives back what the scope allocated when the scope ends.
///
/// Workers of a [`JobSystem`](JobSystem.md) release their scratch arenas when the system stops. Other threads release theirs with [`free_scratch_arena`](free_scratch_arena.md).
///
/// ## Example
///
/// ```cpp
/// {
///   ArenaScope scope(os::scratch_arena());
///   u32* numbers = os::scratch_arena().alloc_array<u32>(100);
///   numbers[99] = 1;
/// }                                 // the 100 numbers are given back here
/// os::free_scratch_arena();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::free_scratch_arena`](free_scratch_arena.md) | Releases the arena. |
/// | [`ArenaScope`](../../memory/ArenaScope.md) | Gives back what a scope allocated. |
Arena& scratch_arena();
/// @page free_scratch_arena  os::free_scratch_arena
/// Releases the calling thread's [scratch arena](scratch_arena.md). The next call to `scratch_arena` on the thread makes a new one. `free_scratch_arena` does nothing if the thread has no scratch arena.
///
/// ## Notes
///
/// Workers of a [`JobSystem`](JobSystem.md) call `free_scratch_arena` when the system stops. Other threads that used `scratch_arena` call it themselves before they end.
///
/// ## Example
///
/// ```cpp
/// Arena& scratch = os::scratch_arena();
/// scratch.alloc(64, 8);
/// os::free_scratch_arena();         // releases every block of the arena
/// os::free_scratch_arena();         // does nothing
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::scratch_arena`](scratch_arena.md) | Makes or returns the arena. |
/// | [`Arena::destroy`](../../memory/Arena/destroy.md) | Releases an arena's blocks. |
void free_scratch_arena();

} // namespace oat::os
