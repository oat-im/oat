// Must not compile when OAT_EXPECT_FAIL is defined, and must compile without it.
// Rule: a format string has one directive for each argument
#include <oat/oat.h>

void use(oat::Str name, oat::u32 count) {
#ifdef OAT_EXPECT_FAIL
  oat::print("%s x%u of %u\n", name, count);
#else
  oat::print("%s x%u\n", name, count);
#endif
}
