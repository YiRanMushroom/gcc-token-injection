// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fmetaclass -ftoken-reflections" }

#include <meta>
import sb;
using namespace std::meta;

static_assert(S::s == 7);
static_assert(v == 7);
static_assert(S{}.d == 7);
static_assert(type_of(^^twice) == ^^long(long));

int main() {
  if (f_inline() != 42) return 1;
  if (f_out() != 42) return 2;
  if (S{}.m() != 42) return 3;
  if (twice(21L) != 42) return 4;
  if (use_local() != 42) return 5;
  if (tf(1) != 42) return 6;
  if (h() != 1011 || h(1) != 111) return 8;
  return 0;
}
