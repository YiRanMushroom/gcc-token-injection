// P4380R1 §2 — a token sequence that is never injected is never parsed or checked
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

consteval void maybe(bool b, std::meta::token_sequence good, std::meta::token_sequence bad) {
  queue_injection(b ? good : bad);
}

struct S {
  consteval {
    maybe(true, ^^{ int ok; }, ^^{ this is not C++ at all ( });
  }
};
static_assert(sizeof(S) == sizeof(int));
