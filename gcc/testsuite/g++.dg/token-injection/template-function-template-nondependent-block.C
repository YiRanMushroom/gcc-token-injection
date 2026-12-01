// P4380R1 §2.3 — a consteval block inside a function template that depends on no template parameter
// DECIDED (follows GCC): every consteval block written in a template is
// evaluated once per instantiation, also when it depends on no template
// parameter.  What it injects exists only in the instantiation, so the
// template's own code cannot name it; code that needs the injected names
// has to be injected too.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

template <class T>
T scaled(T v) {
  consteval { queue_injection(^^{ int factor = 3; }); }
  consteval { queue_injection(^^{ return v * factor; }); }
}
int i = scaled(2);
double d = scaled(1.5);

template <class T>
T scaled2(T v) {
  consteval { queue_injection(^^{ int factor = 3; }); }
  return v * factor;       // { dg-error "'factor' was not declared" }
}
