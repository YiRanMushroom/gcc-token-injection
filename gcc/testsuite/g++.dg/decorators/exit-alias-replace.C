// @m using T = ...; at namespace scope: the alias's own decorator replaces
// it (std::meta::replace) with another alias of the same name.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

using namespace std::meta;

// The decorator sees what the alias stands for.
consteval decorator_result widen(info a) {
  if (dealias(a) != ^^int)
    return keep();
  return replace(^^{ using \id(identifier_of(a)) = long; });
}
@widen using Count = int;
@widen using Ratio = double;
static_assert(std::is_same_v<Count, long> and std::is_same_v<Ratio, double>);

namespace ns { @widen using Inner = int; }
static_assert(std::is_same_v<ns::Inner, long>);

int main() { Count c = 1L << 40; if (c >> 40 != 1) __builtin_abort(); }
