// oat/atomic.h - Atomic<T>.
#pragma once

/// @header
/// `oat/atomic.h` declares `Atomic<T>`, oat's name for `std::atomic<T>`.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/atomic.h>`, or `<oat/oat.h>` for all of core |
/// | Source | [`include/oat/atomic.h`](../../include/oat/atomic.h) |
/// | Library | `oat::core` |
/// | Namespace | `oat` |
/// | Guide | [Threads and jobs](../guide/4-os/03-threads-and-jobs.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Atomic`](atomic/Atomic.md) | A value that several threads may read and change without a lock. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/base.h`](base.md) | The other standard types that oat gives a name. |
/// | [`oat/os/thread.h`](os/thread.md) | Threads, which share data through `Atomic`. |
/// | [`oat/os/jobs.h`](os/jobs.md) | The job system. |

#include <atomic>

#include "base.h"

namespace oat {

/// @page Atomic
/// `Atomic<T>` is an alias for `std::atomic<T>`, a value that several threads may read and change without a lock. It is an alias and not a wrapper, so an `Atomic<T>` is a `std::atomic<T>` and has every member of one.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of the value. It must be trivially copyable, as `std::atomic<T>` requires. |
///
/// ## Notes
///
/// The table lists the members that oat code uses most. The others, such as `fetch_and`, `wait` and `notify_one`, work as the standard defines them. Each member takes an optional `std::memory_order` as its last argument, which is sequentially consistent by default.
///
/// | Function | Description |
/// | --- | --- |
/// | `T load() const` | Returns the value. |
/// | `void store(T desired)` | Replaces the value with `desired`. |
/// | `T exchange(T desired)` | Replaces the value with `desired` and returns the value from before. |
/// | `bool compare_exchange_weak(T& expected, T desired)` | Replaces the value with `desired` and returns `true` if the value equals `expected`. Otherwise copies the value into `expected` and returns `false`. The call may also fail when the values are equal, so call it in a loop. |
/// | `bool compare_exchange_strong(T& expected, T desired)` | Works as `compare_exchange_weak` does, except that the call fails only when the values differ. |
/// | `T fetch_add(T arg)` | Adds `arg` to the value and returns the value from before. Integer, floating-point and pointer types have this member; for a pointer, `arg` is a `ptrdiff_t`. |
/// | `T fetch_sub(T arg)` | Subtracts `arg` from the value and returns the value from before. The same types have this member as have `fetch_add`. |
///
/// The oat lint rejects `std::` in project code, so write `Atomic<T>` rather than `std::atomic<T>`. The `std::memory_order` values are in the standard namespace and have no oat name.
///
/// ## Example
///
/// ```cpp
/// Atomic<u32> hits{0};
/// hits.fetch_add(1);
/// hits.fetch_add(1);
///
/// u32 expected = 2;
/// bool swapped = hits.compare_exchange_strong(expected, 10);
/// OAT_ASSERT(swapped && hits.load() == 10);
///
/// Atomic<bool> done{false};
/// done.store(true);
/// OAT_ASSERT(done.exchange(false));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/os/thread.h`](../os/thread.md) | Threads, which share data through `Atomic`. |
/// | [`oat/os/jobs.h`](../os/jobs.md) | The job system. |
template <class T>
using Atomic = std::atomic<T>;

} // namespace oat
