// P4380R1 §2 — sequences that are unbalanced in ( ) on their own can be completed later and then injected
// Only braces must balance inside a literal; parentheses and brackets need not.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr int sum(auto... v) { return (0 + ... + v); }

consteval std::meta::token_sequence call_sum(int n) {
  auto tok = ^^{
    // NB: no close paren yet
    constexpr int total = ::sum(0
  };
  for (int i = 1; i <= n; ++i) {
    tok += ^^{ , \(std::meta::reflect_constant(i)) };
  }
  // now the close paren
  tok += ^^{ ); };
  return tok;
}

consteval { queue_injection(call_sum(4)); }
static_assert(total == 10);

// A mem-initializer-list built piecewise.
struct P {
  int a, b;
  consteval {
    auto inits = std::meta::list_builder(^^{ , });
    inits += ^^{ a(1) };
    inits += ^^{ b(2) };
    queue_injection(^^{ constexpr P() : \(inits) { } });
  }
};
static_assert(P().a == 1 && P().b == 2);
