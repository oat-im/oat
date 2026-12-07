#include "posix_internal.h"

#include <cerrno>
#include <ctime>

namespace oat::os {

static constexpr i64 NS_PER_SECOND = 1000000000;

u64 now_ns() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<u64>(ts.tv_sec) * NS_PER_SECOND + static_cast<u64>(ts.tv_nsec);
}

void sleep_ns(u64 ns) {
  timespec left;
  left.tv_sec = static_cast<time_t>(ns / NS_PER_SECOND);
  left.tv_nsec = static_cast<long>(ns % NS_PER_SECOND);
  while (nanosleep(&left, &left) != 0 && errno == EINTR) {
  }
}

i64 wall_clock() {
  timespec ts;
  if (clock_gettime(CLOCK_REALTIME, &ts) != 0) return 0;
  return static_cast<i64>(ts.tv_sec) * NS_PER_SECOND + ts.tv_nsec;
}

Result<Calendar> to_calendar(i64 wall_ns, bool local_time) {
  i64 seconds = wall_ns / NS_PER_SECOND;
  i64 nanoseconds = wall_ns % NS_PER_SECOND;
  if (nanoseconds < 0) { // round toward the past, so the fields count forward
    seconds -= 1;
    nanoseconds += NS_PER_SECOND;
  }
  time_t t = static_cast<time_t>(seconds);
  tm fields;
  if (!(local_time ? localtime_r(&t, &fields) : gmtime_r(&t, &fields)))
    return detail::fail(Error::InvalidArgument, "time out of range for the calendar");
  Calendar c;
  c.year = fields.tm_year + 1900;
  c.month = fields.tm_mon + 1;
  c.day = fields.tm_mday;
  c.hour = fields.tm_hour;
  c.minute = fields.tm_min;
  c.second = fields.tm_sec;
  c.nanosecond = static_cast<i32>(nanoseconds);
  c.day_of_week = fields.tm_wday;
  c.utc_offset = static_cast<i32>(fields.tm_gmtoff);
  return c;
}

} // namespace oat::os
