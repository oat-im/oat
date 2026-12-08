#include "test.h"

#include <oat/oat.h>

using namespace oat;

static_assert(sizeof(Uuid) == 16 && alignof(Uuid) == 16);
static_assert(Uuid::v7(0x0190a5c87b1e, 0xc3a, 0x1d2f4b6a8c0e1f23).value ==
              u128::from_halves(0x0190a5c87b1e7c3a, 0x9d2f4b6a8c0e1f23));
static_assert(Uuid::v7(1, 0xfffff, ~u64{0}).version() == 7);
static_assert(Uuid::v7(1234567, 0, 0).unix_ms() == 1234567);
static_assert(Uuid{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23} ==
              Uuid::v7(0x0190a5c87b1e, 0xc3a, 0x1d2f4b6a8c0e1f23));
static_assert(Uuid{0x01a253c6, 0xf2ee, 0x7ea3, 0xa8f1, 0x25a09ecf5accull}.version() == 7);
static_assert(Uuid::v4(U128_MAX) == Uuid{0xffffffff, 0xffff, 0x4fff, 0xbfff, 0xffffffffffff});
static_assert(Uuid::v4(u128()) == Uuid{0, 0, 0x4000, 0x8000, 0});
static_assert(Uuid{}.is_nil() && !Uuid::v7(0, 0, 0).is_nil());

TEST(uuid_text) {
  Uuid id = Uuid::v7(0x0190a5c87b1e, 0xc3a, 0x1d2f4b6a8c0e1f23);
  char text[UUID_TEXT_SIZE];
  CHECK(id.text(text) == "0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23");
  CHECK(Uuid{}.text(text) == "00000000-0000-0000-0000-000000000000");
  CHECK(Uuid{U128_MAX}.text(text) == "ffffffff-ffff-ffff-ffff-ffffffffffff");
  CHECK(Uuid{u128::from_halves(0x0123456789abcdef, 0xfedcba9876543210)}.text(text) ==
        "01234567-89ab-cdef-fedc-ba9876543210");

  char line[64];
  CHECK(format_into(line, "id=%s.", id) == "id=0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23.");
  CHECK(format_into(line, "%.8s|%38s|", id, id) == "0190a5c8|  0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23|");
}

TEST(uuid_parse) {
  Result<Uuid> id = parse_uuid("0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23");
  CHECK(id.has_value());
  CHECK(*id == Uuid::v7(0x0190a5c87b1e, 0xc3a, 0x1d2f4b6a8c0e1f23));
  CHECK(*parse_uuid("0190A5C8-7B1E-7C3A-9D2F-4B6A8C0E1F23") == *id);
  CHECK(!parse_uuid("") && parse_uuid("").error() == Error::InvalidArgument);
  CHECK(!parse_uuid("0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f2"));    // short
  CHECK(!parse_uuid("0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f233"));  // long
  CHECK(!parse_uuid("0190a5c87-b1e-7c3a-9d2f-4b6a8c0e1f23"));   // dash in the wrong place
  CHECK(!parse_uuid("0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1fg3"));   // not hex
  CHECK(!parse_uuid("0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f@3"));
  CHECK(!parse_uuid("0190a5c8 7b1e 7c3a 9d2f 4b6a8c0e1f23"));

  // Every value survives a trip through text.
  Rng rng = Rng::seeded(11);
  char text[UUID_TEXT_SIZE];
  for (u32 i = 0; i < 10000; ++i) {
    Uuid v{u128::from_halves(rng.next_u64(), rng.next_u64())};
    Result<Uuid> back = parse_uuid(v.text(text));
    CHECK(back.has_value() && *back == v);
  }
}

TEST(uuid_bytes_and_order) {
  Uuid id = Uuid::v7(0x0190a5c87b1e, 0xc3a, 0x1d2f4b6a8c0e1f23);
  u8 bytes[16];
  id.to_bytes(bytes);
  const u8 want[16] = {0x01, 0x90, 0xa5, 0xc8, 0x7b, 0x1e, 0x7c, 0x3a, 0x9d, 0x2f, 0x4b, 0x6a, 0x8c, 0x0e, 0x1f, 0x23};
  CHECK(std::memcmp(bytes, want, 16) == 0);
  CHECK(Uuid::from_bytes(want) == id);

  // The order of the values is the order of the bytes and of the text.
  Rng rng = Rng::seeded(5);
  for (u32 i = 0; i < 10000; ++i) {
    Uuid a{u128::from_halves(rng.next_u64() >> (i % 64), rng.next_u64())};
    Uuid b{u128::from_halves(rng.next_u64() >> (i % 64), rng.next_u64())};
    u8 ab[16], bb[16];
    char at[UUID_TEXT_SIZE], bt[UUID_TEXT_SIZE];
    a.to_bytes(ab);
    b.to_bytes(bb);
    CHECK((a < b) == (std::memcmp(ab, bb, 16) < 0));
    CHECK((a < b) == (a.text(at) < b.text(bt)));
  }

  Allocator h = heap();
  Map<Uuid, u32> seen;
  seen.insert(id, 7, h);
  CHECK(seen.find(id) && *seen.find(id) == 7);
  seen.free(h);
}
