// Linkage of added member functions: adding the same member function twice
// in one translation unit is the usual redeclaration error.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

struct S { int x; };
consteval { std::meta::queue_injection (^^S, ^^{ int f () const { return 1; } }); }	// { dg-message "previous" }
consteval { std::meta::queue_injection (^^S, ^^{ int f () const { return 2; } }); }	// { dg-error "cannot be overloaded|redefinition" }

// { dg-prune-output "in token sequence injected here" }
