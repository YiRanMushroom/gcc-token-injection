// P4380R1 §2.1 — a consteval block in a template queues at instantiation: not implemented before milestone M6
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

namespace N {}

template <int I>
struct T {
  consteval {		// { dg-message "sorry, unimplemented: token injection from a 'consteval' block in a template" }
    queue_injection(^^N, ^^{ constexpr int \(std::meta::id("inst", I)) = \(I); });
  }
};
T<1> t1;

template <class U>
struct M {
  consteval {		// { dg-message "sorry, unimplemented: token injection from a 'consteval' block in a template" }
    queue_injection(^^{ int member; });
  }
};
M<int> m;

template <class U>
int f() {
  consteval {		// { dg-message "sorry, unimplemented: token injection from a 'consteval' block in a template" }
    queue_injection(^^{ int local = 1; });
  }
  return 0;
}
int i = f<int>();

// A template that is never instantiated queues nothing.
template <class U>
struct Unused {
  consteval { queue_injection(^^{ this is never parsed }); }
};
