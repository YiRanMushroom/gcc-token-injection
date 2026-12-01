// P4380R1 §4.1 — queue_injection takes a std::meta::token_sequence; reflections and strings are not accepted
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
    auto lb = std::meta::list_builder();
    lb += ^^{ int a; };
    lb += ^^{ int b; };
    queue_injection(lb);
  }
};
static_assert(sizeof(T) == 2 * sizeof(int));
