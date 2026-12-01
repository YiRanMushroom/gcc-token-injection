// P4380R1 §2.3 — queue_injection from a block-scope consteval block injects into the function body
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

int f(int a) {
  int total = a;
  consteval {
    queue_injection(^^{ int local = 10; });
    queue_injection(^^{ static_assert(sizeof(local) == sizeof(int)); });
  }
  total += local;          // the injected declaration is in scope after the block
  {
    consteval { queue_injection(^^{ int local = 100; }); }   // shadows, in the inner block
    total += local;
  }
  return total + local;
}

int main() {
  if (f(1) != 121) __builtin_abort();
}
