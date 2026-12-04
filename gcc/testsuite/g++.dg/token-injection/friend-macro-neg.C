// PROJECT DESIGN (user decisions 2026-12-02, 2026-12-04): a member macro is an error;
// an expression macro is declared `consteval name!(params) = impl;` and has no body.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto impl(seq, seq) -> seq { return ^^{ 1 }; }

consteval nodef!(int);				// { dg-error "expected '= implementation'" }
consteval body!(int) { return 1; }		// { dg-error "expected '= implementation'" }

struct S {
  consteval mem!(int) const = impl;		// { dg-error "expected '= implementation'" }
  static consteval auto raw(seq, seq) -> seq { return ^^{ 2 }; }
  int f() { return raw!() + S::raw!(); }	// { dg-error "'static consteval seq S::raw.seq, seq.' is a member function: macros a" }
  // { dg-error "'S' has no friend macro named 'raw'" "" { target *-*-* } .-1 }
};
int g() { S s; return s.raw!(); }		// { dg-error "macro 'raw' has not been declared" }

// A class qualifier in the receiver form names a base of the class of the
// object.
consteval auto one(seq, seq) -> seq { return ^^{ 1 }; }
struct A { friend consteval auto one(seq, seq) -> seq; };
struct B { };
int h() { A a; return a.B::one!(); }		// { dg-error "'B' is not a base of 'A'" }
// The friends of A are not found through an unrelated class.
int i() { B b; return b.A::one!(); }		// { dg-error "'A' is not a base of 'B'" }
