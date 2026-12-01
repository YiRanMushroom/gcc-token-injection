// P4380R1 §2.4 — several declarations in one injected sequence
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// §2.4 and §2.10 inject many member declarations with one queue_injection
// call; there is no one-declaration-per-injection limit.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

struct S {
  consteval {
    queue_injection(^^{
      int a;
      int b;
      constexpr int sum() const { return a + b; }
    });
  }
};

constexpr S s{1, 2};
static_assert(s.sum() == 3);
static_assert(nonstatic_data_members_of(^^S, std::meta::access_context::unchecked()).size() == 2);

// Built up with += and injected once (§2.4).
struct T {
  consteval {
    auto ts = ^^{ int a; };
    ts = __builtin_token_concat (ts, ^^{ int b; });
    ts = __builtin_token_concat (ts, ^^{ friend constexpr bool operator==(T const&, T const&) = default; });
    queue_injection(ts);
  }
};
static_assert(T{1, 2} == T{1, 2});

// An empty sequence injects nothing.
struct E {
  consteval { queue_injection(^^{ }); }
};
static_assert(nonstatic_data_members_of(^^E, std::meta::access_context::unchecked()).empty());
