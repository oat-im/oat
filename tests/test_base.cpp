#include "test.h"

#include <oat/oat.h>

using namespace oat;

static_assert(sizeof(u8) == 1 && sizeof(u16) == 2 && sizeof(u32) == 4 && sizeof(u64) == 8);
static_assert(sizeof(i8) == 1 && sizeof(i16) == 2 && sizeof(i32) == 4 && sizeof(i64) == 8);
static_assert(sizeof(f32) == 4 && sizeof(f64) == 8);
static_assert(sizeof(usize) == sizeof(void*) && sizeof(isize) == sizeof(void*));
static_assert(sizeof(Error) == 4);
static_assert(sizeof(Array<int>) == 16);

struct OwnsPointer {
  int* p;
  OwnsPointer(const OwnsPointer& o) : p(o.p) {} // user-provided copy: not trivially copyable
};
template <>
constexpr bool oat::is_relocatable<OwnsPointer> = true;

struct NotRelocatable {
  NotRelocatable* self;
  NotRelocatable(const NotRelocatable&) : self(this) {}
};

static_assert(is_relocatable<int>);
static_assert(is_relocatable<Array<int>>);
static_assert(is_relocatable<Map<int, int>>);
static_assert(is_relocatable<StrBuf>);
static_assert(is_relocatable<Pool<int>>);
static_assert(is_relocatable<OwnsPointer>);
static_assert(!is_relocatable<NotRelocatable>);

TEST(base_min_max_clamp_swap) {
  CHECK(oat::min(3, 5) == 3);
  CHECK(oat::max(3, 5) == 5);
  CHECK(oat::clamp(7, 0, 5) == 5);
  CHECK(oat::clamp(-1, 0, 5) == 0);
  CHECK(oat::clamp(3, 0, 5) == 3);
  int a = 1, b = 2;
  oat::swap(a, b);
  CHECK(a == 2 && b == 1);
  int arr[7];
  CHECK(array_count(arr) == 7);
}

static Result<int> half(int v) {
  if (v % 2) return err(Error::InvalidArgument);
  return v / 2;
}

static Result<int> quarter(int v) {
  OAT_TRY(h, half(v));
  OAT_TRY(q, half(h));
  return q;
}

static Result<void> must_be_even(int v) {
  OAT_TRY_VOID(half(v));
  return {};
}

static int defer_early_return(int v, int& ran) {
  OAT_DEFER(++ran);
  if (v < 0) return -1;
  OAT_DEFER(ran += 10);
  return v;
}

TEST(base_bytes_and_bits) {
  u32 from[4] = {1, 2, 3, 4};
  u32 to[4] = {};
  CHECK(oat::memcpy(to, from, sizeof(from)) == to);
  CHECK(oat::memcmp(to, from, sizeof(from)) == 0);
  oat::memmove(to + 1, to, 3 * sizeof(u32));
  CHECK(to[0] == 1 && to[1] == 1 && to[2] == 2 && to[3] == 3);
  CHECK(oat::memcmp(to, from, sizeof(from)) < 0);
  oat::memset(to, 0, sizeof(to));
  CHECK(to[0] == 0 && to[3] == 0);

  CHECK(oat::bit_width(0u) == 0);
  CHECK(oat::bit_width(1u) == 1);
  CHECK(oat::bit_width(255u) == 8);
  CHECK(oat::bit_width(u64{1} << 40) == 41);
}

TEST(base_defer) {
  int order[3] = {};
  int n = 0;
  {
    OAT_DEFER(order[n++] = 1);
    OAT_DEFER(order[n++] = 2);
    int late = 0;
    OAT_DEFER(order[n++] = late); // sees the value at the end of the scope
    late = 3;
    CHECK(n == 0);
  }
  CHECK(n == 3 && order[0] == 3 && order[1] == 2 && order[2] == 1);

  int ran = 0;
  CHECK(defer_early_return(-5, ran) == -1 && ran == 1);
  CHECK(defer_early_return(7, ran) == 7 && ran == 12);

  int laps = 0;
  for (int i = 0; i < 4; ++i) {
    OAT_DEFER(++laps);
    if (i % 2) continue;
  }
  CHECK(laps == 4);

  Allocator h = heap();
  HeapStats before = heap_stats();
  {
    Array<u32> values;
    OAT_DEFER(values.free(h));
    for (u32 i = 0; i < 100; ++i) values.push(i, h);
#if OAT_DEBUG // the heap counts only in a debug build of oat
    CHECK(heap_stats().live_count == before.live_count + 1);
#endif
  }
  CHECK(heap_stats().live_count == before.live_count);
}

TEST(base_result_and_try) {
  Result<int> ok = quarter(12);
  CHECK(ok && *ok == 3);
  Result<int> bad = quarter(6); // 6 -> 3 -> odd
  CHECK(!bad && bad.error() == Error::InvalidArgument);
  CHECK(must_be_even(4).has_value());
  CHECK(!must_be_even(5).has_value());
  CHECK(std::strcmp(error_name(Error::NotFound), "NotFound") == 0);
  CHECK(std::strcmp(error_name(Error::Unknown), "Unknown") == 0);
}

TEST(base_assert_handler) {
  CHECK_ASSERTS(OAT_CHECK(1 == 2));
  CHECK_ASSERTS(assert_fail("x", __FILE__, __LINE__));
#if OAT_DEBUG
  CHECK_ASSERTS(OAT_ASSERT(false));
  CHECK_ASSERTS(OAT_ASSERT_MSG(false, "message"));
  CHECK_ASSERTS(OAT_UNREACHABLE());
#endif
  OAT_ASSERT(true);
  OAT_CHECK(true);

  // Setting a handler returns the one it replaced.
  AssertHandler mine = set_assert_handler(nullptr);
  AssertHandler standard = set_assert_handler(mine);
  CHECK(mine != nullptr && standard != nullptr && mine != standard);
  CHECK(set_assert_handler(mine) == mine);
}
