// P4380R1 §2 — sequences that are unbalanced in ( ) on their own can be completed later and then injected
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// Only braces must balance inside a literal; parentheses and brackets need not.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr int sum(auto... v) { return (0 + ... + v); }

consteval std::meta::info call_sum(int n) {
  auto tok = ^^{
    // NB: no close paren yet
    constexpr int total = ::sum(0
  };
  for (int i = 1; i <= n; ++i) {
    tok = __builtin_token_concat (tok, ^^{ , \(i) });
  }
  // now the close paren
  tok = __builtin_token_concat (tok, ^^{ ); });
  return tok;
}

consteval { queue_injection(call_sum(4)); }
static_assert(total == 10);

// A mem-initializer-list built piecewise.
struct P {
  int a, b;
  consteval {
    // M2: std::meta::list_builder(^^{ , })
    auto inits = ^^{ a(1) };
    inits = __builtin_token_concat (inits, ^^{ , b(2) });
    queue_injection(^^{ constexpr P() : \(inits) { } });
  }
};
static_assert(P().a == 1 && P().b == 2);
