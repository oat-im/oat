// oat/os/time.h - clocks and sleeping.
#pragma once

/// @header
/// Functions that read the monotonic clock and the wall clock, sleep, and split a time into calendar fields.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/os/time.h>`, or `<oat/os.h>` for all of the OS layer |
/// | Source | [`include/oat/os/time.h`](../../../include/oat/os/time.h) |
/// | Library | `oat::sdl3` or `oat::posix`; `oat::os` names whichever one the build of oat has |
/// | Namespace | `oat::os` |
/// | Guide | [Files, paths and time](../../guide/4-os/02-files-and-paths.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::Calendar`](time/Calendar.md) | A time split into year, month, day and the rest. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::now_ns`](time/now_ns.md) | Returns nanoseconds on a monotonic clock, for measuring intervals. |
/// | [`os::sleep_ns`](time/sleep_ns.md) | Sleeps for a number of nanoseconds. |
/// | [`os::wall_clock`](time/wall_clock.md) | Returns nanoseconds since the Unix epoch, in UTC. |
/// | [`os::to_calendar`](time/to_calendar.md) | Splits a `wall_clock` value into calendar fields. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/os/random.h`](random.md) | `UuidGen`, which puts the wall clock into ids. |
/// | [`oat/os/thread.h`](thread.md) | Waits with a timeout. |
/// | [`oat/posix/poll.h`](../posix/poll.md) | `Poller::set_deadline`, which takes a `now_ns` time. |

#include "../base.h"

namespace oat::os {

/// @page now_ns  os::now_ns
/// Returns nanoseconds on a monotonic clock, which never goes back, from a starting point that has no meaning of its own. Use the difference of two values to measure an interval. The value has nothing to do with the time of day.
///
/// ## Return value
///
/// The nanoseconds since the starting point.
///
/// ## Notes
///
/// The starting point is different for each backend. On the `sdl3` backend it is the start of the process, and on the `posix` backend it is the start of the system.
///
/// ## Example
///
/// ```cpp
/// u64 start = os::now_ns();
/// os::sleep_ns(1000000);            // 1 ms
/// u64 took = os::now_ns() - start;
/// OAT_ASSERT(took >= 1000000);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::wall_clock`](wall_clock.md) | Returns the time of day instead. |
/// | [`os::sleep_ns`](sleep_ns.md) | Waits for a number of nanoseconds. |
u64 now_ns();

/// @page sleep_ns  os::sleep_ns
/// Puts the calling thread to sleep for `ns` nanoseconds.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `ns` | The time to sleep, in nanoseconds. |
///
/// ## Notes
///
/// On the `posix` backend, when a signal wakes the thread early, `sleep_ns` sleeps again for the time that is left.
///
/// ## Example
///
/// ```cpp
/// u64 before = os::now_ns();
/// os::sleep_ns(2000000);            // 2 ms
/// OAT_ASSERT(os::now_ns() - before >= 2000000);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::now_ns`](now_ns.md) | Measures how long the sleep took. |
/// | [`oat/os/thread.h`](../thread.md) | Waits that end early when another thread signals. |
void sleep_ns(u64 ns);

/// @page wall_clock  os::wall_clock
/// Returns the time of day as nanoseconds since the Unix epoch, in UTC. The value can jump forward or back when the system clock is set, so use [`now_ns`](now_ns.md) to measure intervals.
///
/// ## Return value
///
/// The nanoseconds since 1 January 1970 at 00:00 UTC, or 0 if the clock cannot be read.
///
/// ## Example
///
/// ```cpp
/// i64 now = os::wall_clock();
/// OAT_ASSERT(now > 0);
/// print("%d seconds since the epoch\n", now / 1000000000);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::to_calendar`](to_calendar.md) | Splits the value into year, month, day and the rest. |
/// | [`os::now_ns`](now_ns.md) | A clock that never jumps. |
i64 wall_clock();

/// @page Calendar  os::Calendar
/// A `Calendar` is a time split into calendar fields. [`to_calendar`](to_calendar.md) fills one from a [`wall_clock`](wall_clock.md) value, in local time or in UTC.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `i32 year` | The year. |
/// | `i32 month` | The month, 1 to 12. |
/// | `i32 day` | The day of the month, 1 to 31. |
/// | `i32 hour` | The hour, 0 to 23. |
/// | `i32 minute` | The minute, 0 to 59. |
/// | `i32 second` | The second, 0 to 60. |
/// | `i32 nanosecond` | The nanosecond, 0 to 999999999. |
/// | `i32 day_of_week` | The day of the week, where 0 is Sunday. |
/// | `i32 utc_offset` | The offset from UTC in seconds, positive east of UTC. |
///
/// ## Example
///
/// ```cpp
/// Result<os::Calendar> utc = os::to_calendar(0, false);
/// OAT_ASSERT(utc && utc->year == 1970 && utc->month == 1 && utc->day == 1);
/// OAT_ASSERT(utc->day_of_week == 4); // a Thursday
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::to_calendar`](to_calendar.md) | Fills a `Calendar`. |
/// | [`os::wall_clock`](wall_clock.md) | The time that a `Calendar` is made from. |
struct Calendar {
  i32 year;
  i32 month;       // 1-12
  i32 day;         // 1-31
  i32 hour;        // 0-23
  i32 minute;      // 0-59
  i32 second;      // 0-60
  i32 nanosecond;  // 0-999999999
  i32 day_of_week; // 0 is Sunday
  i32 utc_offset;  // seconds east of UTC
};

/// @page to_calendar  os::to_calendar
/// Splits `wall_ns`, a [`wall_clock`](wall_clock.md) value, into the fields of a [`Calendar`](Calendar.md), in local time or in UTC.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `wall_ns` | Nanoseconds since the Unix epoch, in UTC. |
/// | `local_time` | `true` for the system's local time zone, `false` for UTC. |
///
/// ## Return value
///
/// The calendar fields of the time.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::InvalidArgument` | The time is out of the calendar's range. |
///
/// ## Notes
///
/// On the `posix` backend, a time before the epoch is rounded toward the past to a whole second, so that `nanosecond` stays between 0 and 999999999.
///
/// ## Example
///
/// ```cpp
/// Result<os::Calendar> today = os::to_calendar(os::wall_clock());
/// if (today) print("%d-%d-%d\n", today->year, today->month, today->day);
///
/// Result<os::Calendar> epoch = os::to_calendar(0, false);
/// OAT_ASSERT(epoch && epoch->year == 1970 && epoch->hour == 0);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::Calendar`](Calendar.md) | The type of the result. |
/// | [`os::wall_clock`](wall_clock.md) | The value that `to_calendar` takes. |
[[nodiscard]] Result<Calendar> to_calendar(i64 wall_ns, bool local_time = true);

} // namespace oat::os
