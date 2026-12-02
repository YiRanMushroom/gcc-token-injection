// Deferred class completion: a class that nothing requires to be complete
// is completed at the end of the translation unit, before the code queued
// by std::meta::at_runtime; its member function bodies are parsed then
// (diagnostics still point into the class body).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

struct E {
  void f () { undeclared_name (); }	// { dg-error "'undeclared_name' was not declared" }
  int g () { return later (); }		// LATER: declared before the end
};

E *pe;

struct F { int a; };
consteval { std::meta::queue_injection (^^F, ^^{ int b; }); }
F *pf;

// Code queued by at_runtime runs after the pending classes are complete.
consteval { std::meta::at_runtime (^^{ static_assert (sizeof (F) == 2 * sizeof (int)); }); }

int later ();
