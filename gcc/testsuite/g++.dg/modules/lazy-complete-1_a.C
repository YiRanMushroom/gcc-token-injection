// Deferred class completion in a module interface: a class of the purview
// is pending after its closing brace, a consteval block adds members to
// it, and it is completed at the end of the translation unit, before the
// CMI is written.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection" }

module;
#include <meta>
export module lazyc;
// { dg-module-cmi lazyc }

export struct P {
  int a = 1;
  int get () const { return a + extra; }
};

consteval { std::meta::queue_injection (^^P, ^^{ int extra = 41; }); }

export struct Q { int q = 5; };
export Q make_q () { return Q {}; }		// completes Q here
consteval { std::meta::queue_injection (^^Q, ^^{ int twice () const { return 2 * q; } }); }
