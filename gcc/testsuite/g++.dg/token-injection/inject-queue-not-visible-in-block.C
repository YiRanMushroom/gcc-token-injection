// P4380R1 §4.1 — a name declared by queued tokens cannot be used later in the same consteval block
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// DECISION NEEDED: when queued injections take effect
// The block's body is parsed in full before it is evaluated, so this holds
// under any flush time the project could pick; the test records that queued
// tokens are never visible to the code that queues them.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

consteval {
  queue_injection(^^{ constexpr int injected_value = 1; });
  int copy = injected_value;   // { dg-error "" }
}
