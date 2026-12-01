// P4380R1 §4.1 — queue_injection takes a std::meta::info; reflections and strings are not accepted
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// token_sequence is a type distinct from std::meta::info (§4) with no
// conversion from it, so these fail in overload resolution.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

struct S {
  consteval {
    queue_injection(^^int);                 // { dg-error "" }
  }
  consteval {
    queue_injection(std::meta::info{});     // { dg-error "" }
  }
  consteval {
    queue_injection("int x;");              // { dg-error "" }
  }
};

// Anything convertible to token_sequence is fine: a list_builder (§2.1
// `queue_injection(forwarders)`).
struct T {
  consteval {
    auto lb = ^^{ };   // M2: std::meta::list_builder()
    lb = __builtin_token_concat (lb, ^^{ int a; });
    lb = __builtin_token_concat (lb, ^^{ int b; });
    queue_injection(lb);
  }
};
static_assert(sizeof(T) == 2 * sizeof(int));
