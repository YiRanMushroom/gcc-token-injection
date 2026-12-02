// X2 decorators exit (needs std::meta::remove: widen replaces the alias) — @m using T = ...;: the alias is a prototype; the decorator re-emits it and adds a second alias
// { dg-do run }
// { dg-skip-if "needs std::meta::remove (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

// The decorator sees what the alias stands for.
consteval auto widen(std::meta::info a) -> std::meta::token_sequence {
  auto name = std::meta::id(identifier_of(a));
  if (dealias(a) == ^^int)
    return ^^{ using \(name) = long; };
  return ^^{ using \(name) = \(dealias(a)); };
}
@widen using Count = int;
@widen using Ratio = double;
static_assert(std::is_same_v<Count, long> and std::is_same_v<Ratio, double>);

int main() { Count c = 1L << 40; if (c >> 40 != 1) __builtin_abort(); }
