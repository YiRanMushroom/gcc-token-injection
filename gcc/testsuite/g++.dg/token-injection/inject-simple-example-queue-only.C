// P4380R1 §4.1 — introductory example with the one-argument queue_injection only (example from P3294R2 §4.4)
// (the two-overload form is queue-ns-paper-example.C)
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>

consteval auto f(std::meta::info r, int val, std::string_view name) {
  return ^^{ constexpr \(r) \(std::meta::id(name)) = \(std::meta::reflect_constant(val)); };
}

constexpr auto r = f(^^int, 42, "x");

namespace N {
  consteval {
    queue_injection(r);
    // injected after the declaration above (queue order)
    queue_injection(^^{ static_assert(N::x == 42); });
  }
}

int main() {
  return N::x != 42;
}
