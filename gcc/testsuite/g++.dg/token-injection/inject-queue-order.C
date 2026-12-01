// P4380R1 §4.1 — queued sequences are injected in the order they were queued
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// The paper relies on this (§2.8 queues a handler member, then the override
// that uses it) without stating it.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

struct S {
  consteval {
    // Each declaration depends on the previous one being visible already.
    queue_injection(^^{ static constexpr int a = 1; });
    queue_injection(^^{ static constexpr int b = a + 1; });
    queue_injection(^^{ static constexpr int c = b + 1; });
    for (int i = 0; i < 3; ++i)
      queue_injection(^^{ int \(std::meta::id("m", i)); });
  }
};

static_assert(S::c == 3);

consteval auto member(int i) {
  return nonstatic_data_members_of(^^S, std::meta::access_context::unchecked())[i];
}
static_assert(nonstatic_data_members_of(^^S, std::meta::access_context::unchecked()).size() == 3);
static_assert(identifier_of(member(0)) == "m0");
static_assert(identifier_of(member(1)) == "m1");
static_assert(identifier_of(member(2)) == "m2");
