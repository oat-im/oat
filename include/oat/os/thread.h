// oat/os/thread.h - threads and synchronization primitives.
#pragma once

/// @header
/// `os::Thread` starts and joins threads. `os::Mutex`, `os::MutexLock`, `os::CondVar` and `os::Semaphore` let threads share data and wait for each other.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/os/thread.h>`, or `<oat/os.h>` for all of the OS layer |
/// | Source | [`include/oat/os/thread.h`](../../../include/oat/os/thread.h) |
/// | Library | `oat::sdl3` or `oat::posix`; `oat::os` names whichever one the build of oat has |
/// | Namespace | `oat::os` |
/// | Guide | [Threads and jobs](../../guide/4-os/03-threads-and-jobs.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::Thread`](thread/Thread.md) | A thread of the program, which runs one function. |
/// | [`os::Mutex`](thread/Mutex.md) | A lock that one thread holds at a time. |
/// | [`os::MutexLock`](thread/MutexLock.md) | Holds a `Mutex` locked until the end of a scope. |
/// | [`os::CondVar`](thread/CondVar.md) | A condition variable, on which a thread sleeps until another thread signals it. |
/// | [`os::Semaphore`](thread/Semaphore.md) | A count that threads take from and add to. |
/// | [`os::ThreadHandle`, `os::MutexHandle`, `os::CondVarHandle`, `os::SemaphoreHandle`](thread/ThreadHandle.md) | The backend's objects, declared but not defined in the header. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::core_count`](thread/core_count.md) | Returns the number of logical processor cores. |
/// | [`os::current_thread_id`](thread/current_thread_id.md) | Returns a number that identifies the calling thread. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/os/jobs.h`](jobs.md) | A job system that runs work on a pool of threads. |
/// | [`oat/atomic.h`](../atomic.md) | Atomic values, for sharing a counter without a lock. |
/// | [`oat/os/time.h`](time.md) | `now_ns` and `sleep_ns`. |

#include "../base.h"

namespace oat::os {

/// @page ThreadHandle  os::ThreadHandle, os::MutexHandle, os::CondVarHandle, os::SemaphoreHandle
/// ```cpp nocheck
/// struct ThreadHandle;
/// struct MutexHandle;
/// struct CondVarHandle;
/// struct SemaphoreHandle;
/// ```
///
/// The backend's thread, mutex, condition variable and semaphore. The header declares these types and does not define them. Each backend defines them, so a program only holds pointers to them, in the `handle` member of [`Thread`](Thread.md), [`Mutex`](Mutex.md), [`CondVar`](CondVar.md) and [`Semaphore`](Semaphore.md).
///
/// ## Notes
///
/// On the `sdl3` backend each handle is SDL's own object under another name. On the `posix` backend each handle is a block that oat allocates from `oat::heap()`.
///
/// ## Example
///
/// ```cpp
/// os::Mutex mutex = os::Mutex::create();
/// os::MutexHandle* handle = mutex.handle;   // only ever a pointer
/// OAT_ASSERT(handle != nullptr);
/// mutex.destroy();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::Thread`](Thread.md) | Holds a `ThreadHandle*`. |
/// | [`os::Mutex`](Mutex.md) | Holds a `MutexHandle*`. |
struct ThreadHandle;
struct MutexHandle;
struct CondVarHandle;
struct SemaphoreHandle;

/// @page Thread  os::Thread
/// A `Thread` holds a pointer to the backend's thread. [`start`](Thread/start.md) runs a function on a new thread, and [`join`](Thread/join.md) waits for that function to return and gives back its result.
///
/// Every started thread must be joined exactly once.
///
/// ## Member types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Fn`](Thread/Fn.md) | The type of the function that a thread runs. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `ThreadHandle* handle` | The backend's thread, or `nullptr` before `start` and after `join`. It starts as `nullptr`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`start`](Thread/start.md) | Starts a thread that calls a function. |
/// | [`join`](Thread/join.md) | Waits for the thread to finish and returns what its function returned. |
/// | [`name`](Thread/name.md) | Returns the name the thread was started with. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::current_thread_id`](current_thread_id.md) | Returns a number that identifies the calling thread. |
/// | [`os::core_count`](core_count.md) | Returns the number of logical processor cores. |
///
/// ## Notes
///
/// `start` allocates from `oat::heap()` on both backends. On the `posix` backend that memory holds the name, and `join` frees it, so a thread that is never joined leaks it.
///
/// ## Example
///
/// ```cpp decl
/// static i32 square(void* ctx) {
///   i32 n = *static_cast<i32*>(ctx);
///   return n * n;
/// }
/// ```
///
/// ```cpp
/// i32 n = 7;
/// Result<os::Thread> worker = os::Thread::start("square", square, &n);
/// OAT_ASSERT(worker.has_value());
///
/// i32 result = worker->join();      // waits for square(&n) to return
/// OAT_ASSERT(result == 49);
/// OAT_ASSERT(worker->handle == nullptr);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::Mutex`](Mutex.md) | Protects data that two threads share. |
/// | [`oat/os/jobs.h`](../jobs.md) | Runs many small pieces of work on a pool of threads. |
struct Thread {
  /// @page Thread/Fn  os::Thread::Fn
  /// The type of the function that a [`Thread`](../Thread.md) runs. The function receives the `ctx` pointer that was given to [`start`](start.md), and its return value is what [`join`](join.md) returns.
  ///
  /// ## Notes
  ///
  /// The thread ends when the function returns. Data that `ctx` points to must stay valid until then.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// static i32 count_bytes(void* ctx) {
  ///   const char* text = static_cast<const char*>(ctx);
  ///   i32 n = 0;
  ///   while (text[n] != '\0') ++n;
  ///   return n;
  /// }
  /// ```
  ///
  /// ```cpp
  /// char text[] = "hello";
  /// os::Thread::Fn fn = count_bytes;
  /// Result<os::Thread> t = os::Thread::start("count", fn, text);
  /// OAT_ASSERT(t.has_value());
  /// i32 n = t->join();
  /// OAT_ASSERT(n == 5);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`start`](start.md) | Starts a thread that calls a function of this type. |
  /// | [`join`](join.md) | Returns what the function returned. |
  using Fn = i32 (*)(void* ctx);

  ThreadHandle* handle = nullptr;

  /// @page Thread/start  os::Thread::start
  /// Starts a new thread that calls `fn(ctx)`, and returns a [`Thread`](../Thread.md) for it. The calling thread does not wait: `start` returns while the new thread runs.
  ///
  /// Debuggers and profilers show `name` for the new thread.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `name` | The name of the thread, a string that ends with a zero byte. On the `posix` backend `start` copies it, and `nullptr` counts as an empty name. |
  /// | `fn` | The function that the thread runs. Its return value is what [`join`](join.md) returns. |
  /// | `ctx` | The pointer that is passed to `fn`. |
  ///
  /// ## Return value
  ///
  /// The thread, whose `handle` is not `nullptr`.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::WouldBlock` | On the `posix` backend, the system lacks the resources for another thread (`EAGAIN`). |
  /// | `Error::PermissionDenied` | On the `posix` backend, the system does not allow the thread (`EPERM`). |
  /// | `Error::InvalidArgument` | On the `posix` backend, the system rejects the settings of the thread (`EINVAL`). |
  /// | `Error::Io` | On the `posix` backend, the system returns any other error. |
  /// | `Error::Unknown` | On the `sdl3` backend, SDL cannot start the thread. |
  ///
  /// [`os::last_error_text`](../../init.md) has the system's message for the failure.
  ///
  /// ## Notes
  ///
  /// On the `posix` backend the name that the system sees is cut to 15 bytes on Linux and to 63 bytes on macOS, at the start of a UTF-8 character. [`name`](name.md) still returns the whole name on that backend.
  ///
  /// Every thread that `start` returns must be joined exactly once.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// static i32 double_it(void* ctx) {
  ///   return *static_cast<i32*>(ctx) * 2;
  /// }
  /// ```
  ///
  /// ```cpp
  /// i32 n = 21;
  /// Result<os::Thread> t = os::Thread::start("doubler", double_it, &n);
  /// if (!t) {
  ///   print("cannot start a thread: %s\n", os::last_error_text());
  /// } else {
  ///   i32 result = t->join();
  ///   OAT_ASSERT(result == 42);
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`join`](join.md) | Waits for the thread that `start` began. |
  /// | [`Fn`](Fn.md) | The type of the function a thread runs. |
  [[nodiscard]] static Result<Thread> start(const char* name, Fn fn, void* ctx);
  /// @page Thread/join  os::Thread::join
  /// Waits until the thread's function returns, then releases the thread and sets `handle` to `nullptr`.
  ///
  /// ## Return value
  ///
  /// The value that the thread's function returned.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `handle` is not `nullptr`. The handle is `nullptr` before [`start`](start.md) and after a first `join`, so a second `join` of the same thread fails the assert.
  ///
  /// ## Notes
  ///
  /// On the `posix` backend `join` frees the memory that `start` allocated from `oat::heap()`.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// static i32 answer(void*) { return 42; }
  /// ```
  ///
  /// ```cpp
  /// Result<os::Thread> t = os::Thread::start("answer", answer, nullptr);
  /// OAT_ASSERT(t.has_value());
  ///
  /// i32 status = t->join();
  /// OAT_ASSERT(status == 42);
  /// OAT_ASSERT(t->handle == nullptr);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`start`](start.md) | Starts the thread that `join` waits for. |
  /// | [`Fn`](Fn.md) | The function whose return value `join` returns. |
  i32 join();
  /// @page Thread/name  os::Thread::name
  /// Returns the name that the thread was started with.
  ///
  /// ## Return value
  ///
  /// The name, a string that ends with a zero byte. If `handle` is `nullptr`, which it is after [`join`](join.md), the result is an empty string.
  ///
  /// ## Notes
  ///
  /// On the `posix` backend `name` returns the whole name, even when the system has cut the name it shows to 15 bytes on Linux or 63 bytes on macOS. The string belongs to the thread and is freed by `join` on that backend.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// static i32 idle(void*) { return 0; }
  /// ```
  ///
  /// ```cpp
  /// Result<os::Thread> t = os::Thread::start("loader", idle, nullptr);
  /// OAT_ASSERT(t.has_value());
  /// print("%s\n", t->name());         // loader
  ///
  /// t->join();
  /// OAT_ASSERT(t->name()[0] == '\0');
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`start`](start.md) | Gives the thread its name. |
  /// | [`os::current_thread_id`](../current_thread_id.md) | Returns a number for the calling thread. |
  const char* name() const;
};

/// @page Mutex  os::Mutex
/// A `Mutex` is a lock that one thread holds at a time. A thread that calls [`lock`](Mutex/lock.md) while another thread holds the mutex sleeps until the mutex is free. Code between `lock` and [`unlock`](Mutex/unlock.md) therefore runs in one thread at a time.
///
/// A `Mutex` is not usable until [`create`](Mutex/create.md) has made it, and it must be released with [`destroy`](Mutex/destroy.md).
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `MutexHandle* handle` | The backend's mutex, or `nullptr` before `create` and after `destroy`. It starts as `nullptr`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`create`](Mutex/create.md) | Makes a mutex. |
/// | [`destroy`](Mutex/destroy.md) | Releases the mutex. |
/// | [`lock`](Mutex/lock.md) | Waits until the calling thread holds the mutex. |
/// | [`try_lock`](Mutex/try_lock.md) | Locks the mutex if no thread holds it, without waiting. |
/// | [`unlock`](Mutex/unlock.md) | Releases the lock that the calling thread holds. |
///
/// ## Notes
///
/// A `Mutex` is not recursive: a thread must not lock a `Mutex` that it already holds. Nothing checks this.
///
/// On the `posix` backend `create` allocates from `oat::heap()`, and `destroy` frees that memory.
///
/// ## Example
///
/// ```cpp decl
/// struct Tally {
///   os::Mutex mutex;
///   u32 count = 0;
/// };
///
/// static i32 add_many(void* ctx) {
///   Tally* tally = static_cast<Tally*>(ctx);
///   for (u32 i = 0; i < 1000; ++i) {
///     tally->mutex.lock();
///     tally->count += 1;
///     tally->mutex.unlock();
///   }
///   return 0;
/// }
/// ```
///
/// ```cpp
/// Tally tally;
/// tally.mutex = os::Mutex::create();
///
/// Result<os::Thread> worker = os::Thread::start("adder", add_many, &tally);
/// OAT_ASSERT(worker.has_value());
/// add_many(&tally);
/// worker->join();
///
/// OAT_ASSERT(tally.count == 2000);
/// tally.mutex.destroy();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::MutexLock`](MutexLock.md) | Locks a mutex and unlocks it at the end of a scope. |
/// | [`os::CondVar`](CondVar.md) | Sleeps with a mutex released until another thread signals. |
/// | [`oat/atomic.h`](../../atomic.md) | Atomic values, for sharing a counter without a lock. |
struct Mutex {
  MutexHandle* handle = nullptr;

  /// @page Mutex/create  os::Mutex::create
  /// Makes a [`Mutex`](../Mutex.md) that no thread holds.
  ///
  /// ## Return value
  ///
  /// The mutex, whose `handle` is not `nullptr`.
  ///
  /// ## Preconditions
  ///
  /// Checks that the system could make the mutex.
  ///
  /// ## Notes
  ///
  /// On the `posix` backend `create` allocates the mutex from `oat::heap()`. Every mutex that `create` makes must be released with [`destroy`](destroy.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Mutex mutex = os::Mutex::create();
  /// OAT_ASSERT(mutex.handle != nullptr);
  ///
  /// mutex.lock();
  /// mutex.unlock();
  /// mutex.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`destroy`](destroy.md) | Releases the mutex that `create` made. |
  /// | [`os::CondVar::create`](../CondVar/create.md) | Makes a condition variable to use with the mutex. |
  static Mutex create();
  /// @page Mutex/destroy  os::Mutex::destroy
  /// Releases the mutex and sets `handle` to `nullptr`.
  ///
  /// ## Notes
  ///
  /// No thread may hold the mutex or wait for it when `destroy` is called. The function does not check this.
  ///
  /// On the `posix` backend `destroy` frees the memory that [`create`](create.md) allocated, and a call on a mutex whose `handle` is `nullptr` does nothing.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Mutex mutex = os::Mutex::create();
  /// mutex.lock();
  /// mutex.unlock();
  ///
  /// mutex.destroy();
  /// OAT_ASSERT(mutex.handle == nullptr);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`create`](create.md) | Makes the mutex that `destroy` releases. |
  void destroy();
  /// @page Mutex/lock  os::Mutex::lock
  /// Waits until no other thread holds the mutex, then makes the calling thread its holder. The calling thread holds the mutex until it calls [`unlock`](unlock.md).
  ///
  /// ## Notes
  ///
  /// The mutex must have been made by [`create`](create.md). The function does not check this.
  ///
  /// A `Mutex` is not recursive. A thread must not call `lock` on a mutex that it already holds, and nothing checks this.
  ///
  /// [`os::MutexLock`](../MutexLock.md) calls `lock` when it is made and `unlock` when it goes out of scope, so that no path out of a block leaves the mutex locked.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Mutex mutex = os::Mutex::create();
  /// u32 shared = 0;
  ///
  /// mutex.lock();
  /// shared += 1;                      // no other thread runs this line now
  /// mutex.unlock();
  ///
  /// OAT_ASSERT(shared == 1);
  /// mutex.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`unlock`](unlock.md) | Releases the lock that `lock` took. |
  /// | [`try_lock`](try_lock.md) | Takes the lock only if it is free, without waiting. |
  /// | [`os::MutexLock`](../MutexLock.md) | Locks for the length of a scope. |
  void lock();
  /// @page Mutex/try_lock  os::Mutex::try_lock
  /// Locks the mutex if no thread holds it. `try_lock` never waits.
  ///
  /// ## Return value
  ///
  /// `true` if the calling thread now holds the mutex, which it must then release with [`unlock`](unlock.md). `false` if another thread holds it.
  ///
  /// ## Notes
  ///
  /// The mutex must have been made by [`create`](create.md). The function does not check this.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Mutex mutex = os::Mutex::create();
  ///
  /// if (mutex.try_lock()) {
  ///   print("got the lock\n");
  ///   mutex.unlock();
  /// }
  /// mutex.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`lock`](lock.md) | Waits for the lock instead of giving up. |
  /// | [`unlock`](unlock.md) | Releases the lock. |
  /// | [`os::Semaphore::try_wait`](../Semaphore/try_wait.md) | Takes from a semaphore without waiting. |
  bool try_lock();
  /// @page Mutex/unlock  os::Mutex::unlock
  /// Releases the mutex, so that another thread can lock it with [`lock`](lock.md) or [`try_lock`](try_lock.md).
  ///
  /// ## Notes
  ///
  /// The calling thread must hold the mutex. The function does not check this.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Mutex mutex = os::Mutex::create();
  ///
  /// mutex.lock();
  /// mutex.unlock();
  ///
  /// bool again = mutex.try_lock();    // the mutex is free again
  /// OAT_ASSERT(again);
  /// if (again) mutex.unlock();
  ///
  /// mutex.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`lock`](lock.md) | Takes the lock that `unlock` releases. |
  /// | [`os::MutexLock`](../MutexLock.md) | Calls `unlock` at the end of a scope. |
  void unlock();
};

/// @page MutexLock  os::MutexLock
/// A `MutexLock` locks a [`Mutex`](Mutex.md) when it is made and unlocks the mutex when it goes out of scope. Every path out of the scope, a `return` included, releases the mutex.
///
/// A `MutexLock` cannot be copied or assigned.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Mutex& mutex` | The mutex that the lock holds. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [(constructor)](MutexLock/MutexLock.md) | Locks a mutex. The copy constructor is deleted. |
/// | [(destructor)](MutexLock/~MutexLock.md) | Unlocks the mutex. |
/// | [`operator=`](MutexLock/operator_assign.md) | Deleted: a `MutexLock` cannot be assigned. |
///
/// ## Example
///
/// ```cpp decl
/// struct Inbox {
///   os::Mutex mutex;
///   u32 unread = 0;
/// };
///
/// static u32 take_all(Inbox& inbox) {
///   os::MutexLock lock(inbox.mutex);
///   u32 n = inbox.unread;
///   inbox.unread = 0;
///   return n;                       // the destructor unlocks after this
/// }
/// ```
///
/// ```cpp
/// Inbox inbox;
/// inbox.mutex = os::Mutex::create();
/// inbox.unread = 3;
///
/// u32 taken = take_all(inbox);
/// OAT_ASSERT(taken == 3);
/// bool free_again = inbox.mutex.try_lock();
/// OAT_ASSERT(free_again);
/// if (free_again) inbox.mutex.unlock();
///
/// inbox.mutex.destroy();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::Mutex`](Mutex.md) | The lock that a `MutexLock` holds. |
/// | [`os::CondVar::wait`](CondVar/wait.md) | Takes the mutex that a `MutexLock` holds and releases it while it sleeps. |
struct MutexLock {
  Mutex& mutex;
  /// @page MutexLock/MutexLock  os::MutexLock::MutexLock
  /// ```cpp nocheck
  /// explicit MutexLock(Mutex& m);                  // (1)
  /// MutexLock(const MutexLock&) = delete;          // (2)
  /// ```
  ///
  /// Makes a [`MutexLock`](../MutexLock.md).
  ///
  /// 1. Stores a reference to `m` in `mutex` and calls `m.lock()`, so that the calling thread holds `m` when the constructor returns.
  /// 2. The copy constructor is deleted. Two copies would each unlock the same mutex.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `m` | The mutex to lock. It must have been made by [`Mutex::create`](../Mutex/create.md), and it must outlive the `MutexLock`. |
  ///
  /// ## Notes
  ///
  /// The constructor waits as [`Mutex::lock`](../Mutex/lock.md) does, and the calling thread must not already hold `m`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Mutex mutex = os::Mutex::create();
  /// u32 total = 0;
  /// {
  ///   os::MutexLock lock(mutex);      // mutex is locked from here
  ///   total += 5;
  /// }                                 // to here
  /// OAT_ASSERT(total == 5);
  /// mutex.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [(destructor)](~MutexLock.md) | Unlocks the mutex that the constructor locked. |
  /// | [`os::Mutex::lock`](../Mutex/lock.md) | The call that the constructor makes. |
  explicit MutexLock(Mutex& m) : mutex(m) { mutex.lock(); }
  /// @page MutexLock/~MutexLock  os::MutexLock::~MutexLock
  /// Calls `mutex.unlock()`, which releases the mutex that the constructor locked. The destructor runs when the `MutexLock` goes out of scope.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Mutex mutex = os::Mutex::create();
  /// {
  ///   os::MutexLock lock(mutex);
  /// }                                 // the destructor unlocks mutex here
  ///
  /// bool free_again = mutex.try_lock();
  /// OAT_ASSERT(free_again);
  /// if (free_again) mutex.unlock();
  /// mutex.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [(constructor)](MutexLock.md) | Locks the mutex that the destructor unlocks. |
  /// | [`os::Mutex::unlock`](../Mutex/unlock.md) | The call that the destructor makes. |
  ~MutexLock() { mutex.unlock(); }
  MutexLock(const MutexLock&) = delete;
  /// @page MutexLock/operator_assign  os::MutexLock::operator=
  /// The copy assignment is deleted, so one `MutexLock` cannot be assigned to another. A `MutexLock` holds one mutex from the moment it is made until it goes out of scope.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// static_assert(!std::is_copy_assignable_v<os::MutexLock>);
  /// static_assert(!std::is_copy_constructible_v<os::MutexLock>);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [(constructor)](MutexLock.md) | The copy constructor is deleted too. |
  MutexLock& operator=(const MutexLock&) = delete;
};

/// @page CondVar  os::CondVar
/// A `CondVar` lets a thread sleep until another thread signals it. A thread waits with a [`Mutex`](Mutex.md) locked, and the wait releases that mutex while the thread sleeps and locks it again before it returns. The thread that changes the condition locks the same mutex, changes the data, and calls [`signal`](CondVar/signal.md) or [`broadcast`](CondVar/broadcast.md).
///
/// A `CondVar` is not usable until [`create`](CondVar/create.md) has made it, and it must be released with [`destroy`](CondVar/destroy.md).
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `CondVarHandle* handle` | The backend's condition variable, or `nullptr` before `create` and after `destroy`. It starts as `nullptr`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`create`](CondVar/create.md) | Makes a condition variable. |
/// | [`destroy`](CondVar/destroy.md) | Releases the condition variable. |
/// | [`wait`](CondVar/wait.md) | Releases a mutex and sleeps until signalled. |
/// | [`wait_timeout`](CondVar/wait_timeout.md) | Releases a mutex and sleeps until signalled or until a time runs out. |
/// | [`signal`](CondVar/signal.md) | Wakes one waiting thread. |
/// | [`broadcast`](CondVar/broadcast.md) | Wakes every waiting thread. |
///
/// ## Notes
///
/// A thread can wake from `wait` or `wait_timeout` without a signal. Wait in a loop that checks the condition again.
///
/// On the `posix` backend `create` allocates from `oat::heap()`, `destroy` frees that memory, and timeouts are measured on the monotonic clock, so setting the system clock does not change how long a wait lasts.
///
/// ## Example
///
/// ```cpp decl
/// struct Mailbox {
///   os::Mutex mutex;
///   os::CondVar ready;
///   i32 message = 0;
///   bool full = false;
/// };
///
/// static i32 post(void* ctx) {
///   Mailbox* box = static_cast<Mailbox*>(ctx);
///   os::MutexLock lock(box->mutex);
///   box->message = 42;
///   box->full = true;
///   box->ready.signal();
///   return 0;
/// }
/// ```
///
/// ```cpp
/// Mailbox box;
/// box.mutex = os::Mutex::create();
/// box.ready = os::CondVar::create();
///
/// Result<os::Thread> sender = os::Thread::start("sender", post, &box);
/// OAT_ASSERT(sender.has_value());
/// {
///   os::MutexLock lock(box.mutex);
///   while (!box.full) box.ready.wait(box.mutex);
///   OAT_ASSERT(box.message == 42);
/// }
/// sender->join();
///
/// box.ready.destroy();
/// box.mutex.destroy();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::Mutex`](Mutex.md) | The lock that a wait releases and takes again. |
/// | [`os::Semaphore`](Semaphore.md) | A count that threads wait on, with no mutex of the caller's. |
struct CondVar {
  CondVarHandle* handle = nullptr;

  /// @page CondVar/create  os::CondVar::create
  /// Makes a [`CondVar`](../CondVar.md) on which no thread waits.
  ///
  /// ## Return value
  ///
  /// The condition variable, whose `handle` is not `nullptr`.
  ///
  /// ## Preconditions
  ///
  /// Checks that the system could make the condition variable.
  ///
  /// ## Notes
  ///
  /// On the `posix` backend `create` allocates the condition variable from `oat::heap()`. On Linux that backend sets the condition variable to measure timeouts on the monotonic clock. Every condition variable that `create` makes must be released with [`destroy`](destroy.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::CondVar cv = os::CondVar::create();
  /// OAT_ASSERT(cv.handle != nullptr);
  ///
  /// cv.signal();                      // nobody waits, so nothing happens
  /// cv.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`destroy`](destroy.md) | Releases the condition variable that `create` made. |
  /// | [`os::Mutex::create`](../Mutex/create.md) | Makes the mutex to wait with. |
  static CondVar create();
  /// @page CondVar/destroy  os::CondVar::destroy
  /// Releases the condition variable and sets `handle` to `nullptr`.
  ///
  /// ## Notes
  ///
  /// No thread may be waiting on the condition variable when `destroy` is called. The function does not check this.
  ///
  /// On the `posix` backend `destroy` frees the memory that [`create`](create.md) allocated, and a call on a condition variable whose `handle` is `nullptr` does nothing.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::CondVar cv = os::CondVar::create();
  /// cv.destroy();
  /// OAT_ASSERT(cv.handle == nullptr);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`create`](create.md) | Makes the condition variable that `destroy` releases. |
  void destroy();
  /// @page CondVar/wait  os::CondVar::wait
  /// Releases `mutex`, sleeps until another thread calls [`signal`](signal.md) or [`broadcast`](broadcast.md), and locks `mutex` again before it returns.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `mutex` | The mutex that protects the condition. The calling thread must hold it. The function does not check this. |
  ///
  /// ## Notes
  ///
  /// `wait` can return without a signal. Call it in a loop that checks the condition again, with `mutex` held.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Gate {
  ///   os::Mutex mutex;
  ///   os::CondVar opened;
  ///   bool open = false;
  /// };
  ///
  /// static i32 open_gate(void* ctx) {
  ///   Gate* gate = static_cast<Gate*>(ctx);
  ///   os::MutexLock lock(gate->mutex);
  ///   gate->open = true;
  ///   gate->opened.signal();
  ///   return 0;
  /// }
  /// ```
  ///
  /// ```cpp
  /// Gate gate;
  /// gate.mutex = os::Mutex::create();
  /// gate.opened = os::CondVar::create();
  ///
  /// Result<os::Thread> opener = os::Thread::start("opener", open_gate, &gate);
  /// OAT_ASSERT(opener.has_value());
  ///
  /// gate.mutex.lock();
  /// while (!gate.open) gate.opened.wait(gate.mutex);
  /// gate.mutex.unlock();
  /// opener->join();
  ///
  /// gate.opened.destroy();
  /// gate.mutex.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`wait_timeout`](wait_timeout.md) | Waits with a limit on the time. |
  /// | [`signal`](signal.md) | Wakes one thread from `wait`. |
  void wait(Mutex& mutex);
  /// @page CondVar/wait_timeout  os::CondVar::wait_timeout
  /// Releases `mutex`, sleeps until another thread calls [`signal`](signal.md) or [`broadcast`](broadcast.md) or until `timeout_ms` milliseconds have passed, and locks `mutex` again before it returns.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `mutex` | The mutex that protects the condition. The calling thread must hold it. The function does not check this. |
  /// | `timeout_ms` | The longest time to sleep, in milliseconds. A negative value waits without a limit, as [`wait`](wait.md) does. |
  ///
  /// ## Return value
  ///
  /// `false` if the time ran out, and `true` otherwise.
  ///
  /// ## Notes
  ///
  /// `wait_timeout` can return `true` without a signal. Call it in a loop that checks the condition again, with `mutex` held.
  ///
  /// On the `posix` backend the time is measured on the monotonic clock, so setting the system clock does not change how long a wait lasts. On that backend a `timeout_ms` of 0 returns `false` at once.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Mutex mutex = os::Mutex::create();
  /// os::CondVar cv = os::CondVar::create();
  ///
  /// mutex.lock();
  /// bool signalled = cv.wait_timeout(mutex, 10);  // nobody signals
  /// mutex.unlock();
  /// OAT_ASSERT(!signalled);
  ///
  /// cv.destroy();
  /// mutex.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`wait`](wait.md) | Waits without a limit on the time. |
  /// | [`os::Semaphore::wait_timeout`](../Semaphore/wait_timeout.md) | Waits on a semaphore with a limit on the time. |
  bool wait_timeout(Mutex& mutex, i32 timeout_ms);
  /// @page CondVar/signal  os::CondVar::signal
  /// Wakes one thread that is waiting on the condition variable in [`wait`](wait.md) or [`wait_timeout`](wait_timeout.md). If no thread is waiting, `signal` does nothing.
  ///
  /// ## Notes
  ///
  /// Change the condition with the waiters' mutex held, then call `signal`, so that a waiter that checks the condition sees the change.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Flag {
  ///   os::Mutex mutex;
  ///   os::CondVar changed;
  ///   bool set = false;
  /// };
  ///
  /// static i32 raise_flag(void* ctx) {
  ///   Flag* flag = static_cast<Flag*>(ctx);
  ///   os::MutexLock lock(flag->mutex);
  ///   flag->set = true;
  ///   flag->changed.signal();         // wakes the one waiter
  ///   return 0;
  /// }
  /// ```
  ///
  /// ```cpp
  /// Flag flag;
  /// flag.mutex = os::Mutex::create();
  /// flag.changed = os::CondVar::create();
  ///
  /// Result<os::Thread> t = os::Thread::start("flag", raise_flag, &flag);
  /// OAT_ASSERT(t.has_value());
  /// {
  ///   os::MutexLock lock(flag.mutex);
  ///   while (!flag.set) flag.changed.wait(flag.mutex);
  /// }
  /// t->join();
  ///
  /// flag.changed.destroy();
  /// flag.mutex.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`broadcast`](broadcast.md) | Wakes every waiting thread instead of one. |
  /// | [`wait`](wait.md) | Sleeps until `signal` is called. |
  void signal();
  /// @page CondVar/broadcast  os::CondVar::broadcast
  /// Wakes every thread that is waiting on the condition variable in [`wait`](wait.md) or [`wait_timeout`](wait_timeout.md). Each woken thread locks its mutex again before its wait returns, so the threads leave the wait one at a time.
  ///
  /// ## Notes
  ///
  /// Use `broadcast` when a change lets more than one waiter go on, such as a flag that tells every worker to stop.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct StartLine {
  ///   os::Mutex mutex;
  ///   os::CondVar go;
  ///   bool started = false;
  /// };
  ///
  /// static i32 runner(void* ctx) {
  ///   StartLine* line = static_cast<StartLine*>(ctx);
  ///   os::MutexLock lock(line->mutex);
  ///   while (!line->started) line->go.wait(line->mutex);
  ///   return 1;
  /// }
  /// ```
  ///
  /// ```cpp
  /// StartLine line;
  /// line.mutex = os::Mutex::create();
  /// line.go = os::CondVar::create();
  ///
  /// Result<os::Thread> a = os::Thread::start("runner a", runner, &line);
  /// Result<os::Thread> b = os::Thread::start("runner b", runner, &line);
  /// OAT_ASSERT(a.has_value() && b.has_value());
  /// {
  ///   os::MutexLock lock(line.mutex);
  ///   line.started = true;
  ///   line.go.broadcast();            // wakes both runners
  /// }
  /// i32 finished = a->join() + b->join();
  /// OAT_ASSERT(finished == 2);
  ///
  /// line.go.destroy();
  /// line.mutex.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`signal`](signal.md) | Wakes one waiting thread instead of all. |
  /// | [`wait`](wait.md) | Sleeps until `broadcast` or `signal` is called. |
  void broadcast();
};

/// @page Semaphore  os::Semaphore
/// A `Semaphore` holds a count. [`wait`](Semaphore/wait.md) takes one from the count and sleeps while the count is zero, and [`signal`](Semaphore/signal.md) adds one. A semaphore can count the free slots in a queue or the items waiting in it, and a thread waits on it without a mutex of its own.
///
/// A `Semaphore` is not usable until [`create`](Semaphore/create.md) has made it, and it must be released with [`destroy`](Semaphore/destroy.md).
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `SemaphoreHandle* handle` | The backend's semaphore, or `nullptr` before `create` and after `destroy`. It starts as `nullptr`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`create`](Semaphore/create.md) | Makes a semaphore with a starting count. |
/// | [`destroy`](Semaphore/destroy.md) | Releases the semaphore. |
/// | [`wait`](Semaphore/wait.md) | Waits until the count is above zero, then takes one from it. |
/// | [`try_wait`](Semaphore/try_wait.md) | Takes one from the count if it is above zero, without waiting. |
/// | [`wait_timeout`](Semaphore/wait_timeout.md) | Waits until the count is above zero or a time runs out. |
/// | [`signal`](Semaphore/signal.md) | Adds one to the count and wakes one waiting thread. |
///
/// ## Notes
///
/// On the `posix` backend a semaphore is a count under a mutex and a condition variable, which `create` allocates from `oat::heap()` and `destroy` frees. Its timeouts are measured on the monotonic clock.
///
/// ## Example
///
/// ```cpp decl
/// struct Done {
///   os::Semaphore finished;
///   i32 result = 0;
/// };
///
/// static i32 work(void* ctx) {
///   Done* done = static_cast<Done*>(ctx);
///   done->result = 6 * 7;
///   done->finished.signal();
///   return 0;
/// }
/// ```
///
/// ```cpp
/// Done done;
/// done.finished = os::Semaphore::create(0);
///
/// Result<os::Thread> t = os::Thread::start("worker", work, &done);
/// OAT_ASSERT(t.has_value());
/// done.finished.wait();             // sleeps until work() signals
/// OAT_ASSERT(done.result == 42);
/// t->join();
///
/// done.finished.destroy();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::CondVar`](CondVar.md) | Waits for a condition that a mutex protects. |
/// | [`oat/os/jobs.h`](../jobs.md) | Runs work on a pool of threads. |
struct Semaphore {
  SemaphoreHandle* handle = nullptr;

  /// @page Semaphore/create  os::Semaphore::create
  /// Makes a [`Semaphore`](../Semaphore.md) whose count is `initial_value`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `initial_value` | The starting count: the number of times [`wait`](wait.md) can return before a [`signal`](signal.md). |
  ///
  /// ## Return value
  ///
  /// The semaphore, whose `handle` is not `nullptr`.
  ///
  /// ## Preconditions
  ///
  /// Checks that the system could make the semaphore.
  ///
  /// ## Notes
  ///
  /// On the `posix` backend `create` allocates the semaphore from `oat::heap()`. Every semaphore that `create` makes must be released with [`destroy`](destroy.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Semaphore slots = os::Semaphore::create(2);
  ///
  /// bool first = slots.try_wait();
  /// bool second = slots.try_wait();
  /// bool third = slots.try_wait();
  /// OAT_ASSERT(first && second && !third);
  ///
  /// slots.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`destroy`](destroy.md) | Releases the semaphore that `create` made. |
  static Semaphore create(u32 initial_value);
  /// @page Semaphore/destroy  os::Semaphore::destroy
  /// Releases the semaphore and sets `handle` to `nullptr`.
  ///
  /// ## Notes
  ///
  /// No thread may be waiting on the semaphore when `destroy` is called. The function does not check this.
  ///
  /// On the `posix` backend a thread that returns from [`wait`](wait.md) may destroy the semaphore at once, because [`signal`](signal.md) does not touch the semaphore after a waiter can have returned.
  ///
  /// On the `posix` backend `destroy` frees the memory that [`create`](create.md) allocated, and a call on a semaphore whose `handle` is `nullptr` does nothing.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Semaphore sem = os::Semaphore::create(0);
  /// sem.destroy();
  /// OAT_ASSERT(sem.handle == nullptr);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`create`](create.md) | Makes the semaphore that `destroy` releases. |
  void destroy();
  /// @page Semaphore/wait  os::Semaphore::wait
  /// Waits until the count is above zero, then takes one from it. If the count is above zero already, `wait` takes one and returns without sleeping.
  ///
  /// ## Notes
  ///
  /// The semaphore must have been made by [`create`](create.md). The function does not check this.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// static i32 ping(void* ctx) {
  ///   static_cast<os::Semaphore*>(ctx)->signal();
  ///   return 0;
  /// }
  /// ```
  ///
  /// ```cpp
  /// os::Semaphore sem = os::Semaphore::create(0);
  ///
  /// Result<os::Thread> t = os::Thread::start("ping", ping, &sem);
  /// OAT_ASSERT(t.has_value());
  /// sem.wait();                       // returns once ping() has signalled
  /// t->join();
  ///
  /// sem.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`signal`](signal.md) | Adds one to the count and wakes a waiter. |
  /// | [`try_wait`](try_wait.md) | Takes one without waiting. |
  /// | [`wait_timeout`](wait_timeout.md) | Waits with a limit on the time. |
  void wait();
  /// @page Semaphore/try_wait  os::Semaphore::try_wait
  /// Takes one from the count if the count is above zero. `try_wait` never sleeps.
  ///
  /// ## Return value
  ///
  /// `true` if it took one from the count, and `false` if the count was zero.
  ///
  /// ## Notes
  ///
  /// On the `posix` backend `try_wait` is [`wait_timeout`](wait_timeout.md) with a timeout of 0.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Semaphore sem = os::Semaphore::create(1);
  ///
  /// bool took = sem.try_wait();
  /// bool again = sem.try_wait();
  /// OAT_ASSERT(took && !again);       // the count was 1, and is now 0
  ///
  /// sem.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`wait`](wait.md) | Sleeps until the count is above zero. |
  /// | [`os::Mutex::try_lock`](../Mutex/try_lock.md) | Takes a mutex without waiting. |
  bool try_wait();
  /// @page Semaphore/wait_timeout  os::Semaphore::wait_timeout
  /// Waits until the count is above zero or until `timeout_ms` milliseconds have passed. If the count is above zero, `wait_timeout` takes one from it.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `timeout_ms` | The longest time to wait, in milliseconds. A negative value waits without a limit, as [`wait`](wait.md) does. A value of 0 does not wait, as [`try_wait`](try_wait.md) does. |
  ///
  /// ## Return value
  ///
  /// `true` if it took one from the count, and `false` if the time ran out.
  ///
  /// ## Notes
  ///
  /// On the `posix` backend the time is measured on the monotonic clock, so setting the system clock does not change how long a wait lasts.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Semaphore sem = os::Semaphore::create(0);
  ///
  /// bool got = sem.wait_timeout(10);  // nobody signals
  /// OAT_ASSERT(!got);
  ///
  /// sem.signal();
  /// got = sem.wait_timeout(10);
  /// OAT_ASSERT(got);
  ///
  /// sem.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`wait`](wait.md) | Waits without a limit on the time. |
  /// | [`os::CondVar::wait_timeout`](../CondVar/wait_timeout.md) | Waits on a condition variable with a limit on the time. |
  bool wait_timeout(i32 timeout_ms);
  /// @page Semaphore/signal  os::Semaphore::signal
  /// Adds one to the count and wakes one thread that is waiting in [`wait`](wait.md) or [`wait_timeout`](wait_timeout.md). If no thread is waiting, the count keeps the one for the next `wait`.
  ///
  /// ## Notes
  ///
  /// On the `posix` backend `signal` wakes the waiter before it releases the semaphore's own mutex, so it does not touch the semaphore after a waiter can have returned. The waiter may therefore [`destroy`](destroy.md) the semaphore as soon as its `wait` returns.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::Semaphore sem = os::Semaphore::create(0);
  ///
  /// sem.signal();
  /// sem.signal();
  /// bool a = sem.try_wait();
  /// bool b = sem.try_wait();
  /// bool c = sem.try_wait();
  /// OAT_ASSERT(a && b && !c);         // two signals, two takes
  ///
  /// sem.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`wait`](wait.md) | Takes the one that `signal` adds. |
  /// | [`os::CondVar::signal`](../CondVar/signal.md) | Wakes a waiter but keeps no count. |
  void signal();
};

/// @page core_count  os::core_count
/// Returns the number of logical processor cores.
///
/// ## Return value
///
/// The number of logical cores, at least 1. If the system cannot tell, the result is 1.
///
/// ## Notes
///
/// On the `posix` backend the count is of the cores that are online. On the `sdl3` backend it is what SDL reports.
///
/// ## Example
///
/// ```cpp
/// u32 cores = os::core_count();
/// OAT_ASSERT(cores >= 1);
/// print("%u cores\n", cores);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/os/jobs.h`](../jobs.md) | Runs work on a pool of threads. |
/// | [`os::Thread::start`](Thread/start.md) | Starts one thread. |
u32 core_count();

/// @page current_thread_id  os::current_thread_id
/// Returns a number that identifies the calling thread. Two threads that run at the same time get different numbers.
///
/// ## Return value
///
/// The id of the calling thread.
///
/// ## Notes
///
/// On Linux with the `posix` backend the id is the one that debuggers and profilers show. On macOS with the `posix` backend it is the system's thread id, and on the `sdl3` backend it is SDL's.
///
/// ## Example
///
/// ```cpp decl
/// static i32 report_id(void* ctx) {
///   *static_cast<u64*>(ctx) = os::current_thread_id();
///   return 0;
/// }
/// ```
///
/// ```cpp
/// u64 worker_id = 0;
/// Result<os::Thread> t = os::Thread::start("id", report_id, &worker_id);
/// OAT_ASSERT(t.has_value());
/// t->join();
///
/// OAT_ASSERT(worker_id != os::current_thread_id());
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::Thread::name`](Thread/name.md) | Returns the name of a started thread. |
u64 current_thread_id();

} // namespace oat::os
