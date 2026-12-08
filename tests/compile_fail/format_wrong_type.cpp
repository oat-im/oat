// Must not compile when OAT_EXPECT_FAIL is defined, and must compile without it.
// Rule: a format directive must fit the type of its argument
#include <oat/oat.h>

void use(oat::Allocator& a, oat::Str name) {
  oat::StrBuf out;
#ifdef OAT_EXPECT_FAIL
  out.appendf(a, "%d items", name);
#else
  out.appendf(a, "%s items", name);
#endif
  out.free(a);
}
