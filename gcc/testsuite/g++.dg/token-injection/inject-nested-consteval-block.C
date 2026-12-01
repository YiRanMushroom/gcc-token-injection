// P4380R1 §4.1 — injected tokens that themselves contain a consteval block which queues more
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// DECISION NEEDED: nested injection order and re-entrancy
// The paper is silent.  Assumed: the inner block is evaluated when the parser
// reaches it inside the injected tokens, and its own queue is drained right
// after it, before the rest of the outer injected tokens.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

struct S {
  consteval {
    queue_injection(^^{
      static constexpr int a = 1;
      consteval { queue_injection(^^{ static constexpr int b = a + 1; }); }
      static constexpr int c = b + 1;
    });
  }
};
static_assert(S::c == 3);
