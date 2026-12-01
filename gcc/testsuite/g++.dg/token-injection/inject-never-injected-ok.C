// P4380R1 §2 — a token sequence that is never injected is never parsed or checked
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

consteval void maybe(bool b, std::meta::info good, std::meta::info bad) {
  queue_injection(b ? good : bad);
}

struct S {
  consteval {
    maybe(true, ^^{ int ok; }, ^^{ this is not C++ at all ( });
  }
};
static_assert(sizeof(S) == sizeof(int));
