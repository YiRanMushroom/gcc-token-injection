// P4380R1 §4.1 — queue_injection(ts) from a namespace-scope consteval block injects at namespace scope
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>

consteval auto decl(std::meta::info r, int val, std::string_view name) {
  return ^^{ constexpr \(r) \(std::meta::id(name)) = \(val); };
}

consteval {
  queue_injection(decl(^^int, 42, "x"));
}
static_assert(x == 42);
static_assert(^^x == ^^::x);

namespace N {
  consteval {
    queue_injection(decl(^^long, 7, "y"));
    queue_injection(^^{ constexpr int twice(int v) { return 2 * v; } });
  }
  static_assert(y == 7);
}
static_assert(N::y == 7);
static_assert(N::twice(N::y) == 14);
static_assert(parent_of(^^N::y) == ^^N);
