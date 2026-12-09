# 128-bit integers and ids

Do arithmetic that does not fit 64 bits with `u128` and `i128`, and keep, compare, print and parse ids with `Uuid`.

`u128` and `i128` are in [`oat/int128.h`](../../../include/oat/int128.h) and `Uuid` is in [`oat/uuid.h`](../../../include/oat/uuid.h). This chapter assumes you have read [Printing and formatting](05-printing.md) and [Sorting and searching](09-sorting-and-searching.md).

## A number wider than 64 bits

A `u64` holds values up to about 1.8 × 10^19. Multiply two large `u64` values and the result does not fit: the top half is lost. A `u128` holds the whole product:

```cpp
u64 a = 6000000000, b = 7000000000;
u64 lost = a * b;              // wraps: the true product needs 66 bits
u128 kept = u128(a) * b;       // 42000000000000000000
print("%u\n%u\n", lost, kept);
```

`u128` is unsigned and `i128` is signed. Both have the operators of the built-in integers: `+ - * / %`, the comparisons, `& | ^ ~` and the shifts.

| You write | You get |
| --- | --- |
| `u128 v = 7;` | A `u128` from a 64-bit value. |
| `u128(1) << 100` | A value above 64 bits. There are no 128-bit literals, so build one by shifting or with `from_halves`. |
| `u128::from_halves(high, low)` | A value from its high and low 64 bits. |
| `v.hi`, `v.lo` | Those two halves. |
| `static_cast<u64>(v)` | The low 64 bits. The conversion down is explicit, because it can lose the top half. |
| `i128(-5)`, `x.is_negative()` | A signed value, and its sign. |
| `U128_MAX`, `I128_MAX`, `I128_MIN` | The limits. |

`%u`, `%d`, `%x` and `%b` print `u128` and `i128`, with the widths and flags of any other integer. `parse_int<u128>(text)` and `parse_int<i128>(text)` read them back.

## What 128-bit integers are for

- **A product of two 64-bit numbers.** Scaling a count by a ratio, `count * numerator / denominator`, overflows in the multiplication long before the result is large. Do the multiplication in `u128` and convert the quotient back.
- **Fixed-point money and time.** Examples are nanoseconds times a rate, or an amount times an exchange rate with many decimal places.
- **A 128-bit value that is one thing.** Examples are a hash, an address or an id. One `u128` compares and sorts as a number, where two `u64` fields need a comparison written for them.

```cpp
// How far through a download, in parts per million, without overflow.
u64 done = 14000000000000, total = 16000000000000;
u64 ppm = static_cast<u64>(u128(done) * 1000000 / total);   // 875000
```

Adding, subtracting and multiplying wrap around on overflow, for both types. Dividing by zero, dividing `I128_MIN` by -1, and shifting by 128 or more each stop a debug build with an assert.

> [!NOTE]
> `u128` and `i128` have the same size, alignment and layout on every compiler, so a struct that holds one can be written to a file by one build and read by another. Where the compiler has a 128-bit integer of its own, the operators use it.

## Uuid: an id that is one number

A UUID is a 128-bit id that can be made on any machine without asking a central counter, and is written as 32 hex digits in five groups. oat's `Uuid` is one `u128`, named `value`:

```cpp
Uuid id{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23};
print("%s\n", id);   // 0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23
```

The constructor takes the five groups as they are written. `%s` prints the 36 characters.

![A version 7 Uuid drawn as one 128-bit number. The first 48 bits are the time in milliseconds, then 4 bits that hold the version, 7, then 12 random bits, 2 bits that mark the variant, and 62 random bits. The first 64 bits are value.hi and the rest value.lo. Written out it is 0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23, where the first twelve digits are the time.](../../images/guide/core-uuid.svg "The time is at the top of the number, so ids sort by when they were made.")

The digit that starts the third group is the **version**, which says how the id was made. Two are in common use:

| Version | Made from | Sorts by time |
| --- | --- | --- |
| 4 | 122 random bits. | No. |
| 7 | The time in milliseconds, then 74 random bits. | Yes. |

Prefer version 7 for the key of a table or the name of a file. New rows land at the end of an index instead of all over it, and a listing sorted by id is in order of creation.

## A program with ids

The next program builds three version 7 ids by hand, with times out of order, then sorts them, prints them and reads one back from text.

<details>
<summary>The build file for this program</summary>

```cmake file=core-ids/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_ids LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(ids src/main.cpp)
oat_use(ids LINT src)
```

</details>

```cpp file=core-ids/src/main.cpp
using namespace oat;

struct Order {
  Uuid id;
  Str what;
};

int main() {
  Allocator h = heap();
  Array<Order> orders;
  OAT_DEFER(orders.free(h));

  // Uuid::v7(time in milliseconds, 12 bits, 62 bits). A real program gets
  // the time and the random bits from os::UuidGen.
  orders.push({Uuid::v7(1700000000300, 0x1a2, 0x0123456789abcdef), "taro milk tea"}, h);
  orders.push({Uuid::v7(1700000000100, 0xfff, 0x3fffffffffffffff), "matcha latte"}, h);
  orders.push({Uuid::v7(1700000000200, 0x000, 0x0000000000000001), "oat flat white"}, h);

  // An id compares as a number, and the time is at the top of the number.
  sort(orders.span(), [](const Order& a, const Order& b) { return a.id < b.id; });
  for (const Order& o : orders) {
    print("%s  %u ms  %s\n", o.id, o.id.unix_ms() % 1000, o.what);
  }

  // Text to id. parse_uuid returns an error for text that is not an id.
  Result<Uuid> found = parse_uuid("018bcfe5-6864-7fff-bfff-ffffffffffff");
  print("parsed: %s, version %u\n", found.has_value(), found ? found->version() : 0);
  print("is the matcha latte: %s\n", found && *found == orders[0].id);
  print("not an id: %s\n", parse_uuid("018bcfe5-6864").has_value());

  // Id to text in an array of your own, for a file name or a protocol.
  char text[UUID_TEXT_SIZE];
  Str written = orders[0].id.text(text);
  print("%u characters, ends in %s\n", written.size(), written.substr(24));
  return 0;
}
```

```console run=core-ids
$ ./build/ids
018bcfe5-6864-7fff-bfff-ffffffffffff  100 ms  matcha latte
018bcfe5-68c8-7000-8000-000000000001  200 ms  oat flat white
018bcfe5-692c-71a2-8123-456789abcdef  300 ms  taro milk tea
parsed: true, version 7
is the matcha latte: true
not an id: false
36 characters, ends in ffffffffffff
```

The matcha latte's random bits are all ones and it still sorts first, because its time is the earliest and the time is compared before anything else.

| Call | What it does |
| --- | --- |
| `Uuid::v7(ms, a, b)` | Builds a version 7 id from a time and two groups of bits. It sets the version and variant itself. |
| `Uuid::v4(random)` | Builds a version 4 id from a `u128` of random bits. |
| `a < b`, `a == b` | Compare the two `value` numbers. The order is the same as the order of the bytes and of the text. |
| `id.unix_ms()`, `id.version()` | The time in a version 7 id, and the version digit. |
| `parse_uuid(text)` | Reads the 36-character form, in either case of letters. A `Result<Uuid>`: `InvalidArgument` for anything else. |
| `id.text(array)` | Writes the 36 characters into an array of at least `UUID_TEXT_SIZE` and returns them as a `Str`. No zero byte is written. |
| `id.to_bytes(out)`, `Uuid::from_bytes(in)` | The 16 bytes in the order they are stored in files and sent over a network. |

A `Uuid` works as the key of a `Map` or a `Set` with nothing more to write: it is 16 bytes with no padding.

> [!IMPORTANT]
> An id is only as hard to guess as its random bits. The ids in the program above were typed in. Real ones come from `os::UuidGen`, in [Secure random numbers and ids](../4-os/07-random-and-ids.md).

## When not to use `u128` or `Uuid`

| Situation | Use instead |
| --- | --- |
| A value that fits 64 bits | `u64`. A `u128` is twice the size, and its division is several times slower. |
| An id for something inside one program: an entity, a row of a pool | A `Handle` or an index, as in [Pools and handles](07-pools-and-handles.md). They are 4 or 8 bytes and need no random numbers. |
| A number wider than 128 bits | A big-integer library. |
| An id whose time must stay private | Version 4. A version 7 id tells anyone who sees it when it was made. |

## In short

| You write | It means |
| --- | --- |
| `u128(a) * b` | The full product of two 64-bit numbers. |
| `u128::from_halves(high, low)`, `v.hi`, `v.lo` | A 128-bit value from, and as, two 64-bit halves. |
| `print("%u %x", v, v)` | 128-bit integers print as any integer does. |
| `Uuid{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23}` | An id written out in code. |
| `print("%s", id)`, `id.text(array)` | The 36-character form. |
| `parse_uuid(text)` | Text to a `Result<Uuid>`. |
| `a.id < b.id` | Version 7 ids sort by the time they were made. |

---

Next: [Writing an allocator](12-custom-allocators.md)
