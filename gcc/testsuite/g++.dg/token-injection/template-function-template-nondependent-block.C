// P4380R1 §2.3 — a consteval block inside a function template that depends on no template parameter
// DECISION NEEDED: when a non-dependent consteval block in a template is evaluated.
// P4380R1 is silent.  Either once at the template definition (its tokens then
// become part of the template and are instantiated normally), or once per
// instantiation.  Assumed: at the definition, like any other non-dependent
// construct; injected declarations are then visible to the rest of the
// template.  (§2.1's remark that the injecting calls "will not be run until
// instantiation" is about calls that take `^^Iface`, i.e. dependent ones.)
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

template <class T>
T scaled(T v) {
  consteval { queue_injection(^^{ int factor = 3; }); }
  return v * factor;       // found at definition time under the assumption above
}

int main() {
  if (scaled(2) != 6) __builtin_abort();
  if (scaled(1.5) != 4.5) __builtin_abort();
}
