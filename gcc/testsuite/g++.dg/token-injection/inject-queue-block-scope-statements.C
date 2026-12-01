// P4380R1 §2.3 — injecting non-declaration statements into a function body
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// §2.3 queues expression statements (`test(...);`) from a consteval block
// inside main: at block scope any statement may be injected.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

int f() {
  int n = 0;
  consteval {
    queue_injection(^^{ n += 1; });
    queue_injection(^^{ for (int i = 0; i < 3; ++i) n += 10; });
    queue_injection(^^{ if (n == 31) { n = 42; } });
  }
  return n;
}

// As in §2.3: one statement queued per loop iteration.
int g() {
  int n = 0;
  consteval {
    for (int i = 1; i <= 4; ++i) {
      queue_injection(^^{ n += \(i); });
    }
  }
  return n;
}

int main() {
  if (f() != 42) __builtin_abort();
  if (g() != 10) __builtin_abort();
}
