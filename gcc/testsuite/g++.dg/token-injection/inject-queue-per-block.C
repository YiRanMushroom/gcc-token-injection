// P4380R1 §4.1 — the queue belongs to one consteval block's evaluation; each block injects into its own context
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// DECISION NEEDED: when queued injections take effect
// "The current context" is assumed to be the scope in which the consteval
// block that is being evaluated stands, and the queue is flushed per block.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>

consteval void add(std::string_view name) {
  queue_injection(^^{ static constexpr int \(std::meta::id(name)) = 1; });
}

struct A {
  consteval { add("in_a"); }
  struct Inner {
    consteval { add("in_inner"); }
  };
  consteval { add("in_a_too"); }
};
consteval { add("at_global"); }

static_assert(A::in_a + A::in_a_too + A::Inner::in_inner + ::at_global == 4);
static_assert(parent_of(^^A::Inner::in_inner) == ^^A::Inner);
static_assert(parent_of(^^A::in_a_too) == ^^A);

// A block that queues nothing injects nothing.
struct B {
  consteval { }
  consteval { auto unused = ^^{ int x; }; }
};
static_assert(nonstatic_data_members_of(^^B, std::meta::access_context::unchecked()).empty());
