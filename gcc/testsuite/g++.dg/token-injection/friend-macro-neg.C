// PROJECT DESIGN (user decisions 2026-12-02): a member macro is an error;
// an expression macro is declared `= default` and has no body.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto impl(seq, seq) -> seq { return ^^{ 1 }; }

[[=std::meta::macro_expr(^^impl)]] decltype(auto) nodef(int);
[[=std::meta::macro_expr(^^impl)]] decltype(auto) body(int) { return 1; }

struct S {
  [[=std::meta::macro_expr(^^impl)]] decltype(auto) mem(int) const = default;
  [[=std::meta::macro_expr(^^impl)]] decltype(auto) mem2(int) const;
  [[=std::meta::macro_expr(^^impl)]] friend decltype(auto) fr(S);
  static consteval auto raw(seq, seq) -> seq { return ^^{ 2 }; }
  int f() { return raw!() + S::raw!(); }
};
int g() { S s; return s.raw!(); }

// A class qualifier in the receiver form names a base of the class of the
// object.
consteval auto one(seq, seq) -> seq { return ^^{ 1 }; }
struct A { friend consteval auto one(seq, seq) -> seq; };
struct B { };
int h() { A a; return a.B::one!(); }
// The friends of A are not found through an unrelated class.
int i() { B b; return b.A::one!(); }

// { dg-error "expression macro 'decltype.auto. nodef.int.' must be declared '= defau" "" { target *-*-* } 12 }
// { dg-error "expression macro 'decltype.auto. body.int.' cannot have a body" "" { target *-*-* } 13 }
// { dg-error "expression macro 'decltype.auto. S::mem.int. const' is declared as a m" "" { target *-*-* } 16 }
// { dg-error "expression macro 'decltype.auto. S::mem2.int. const' is declared as a" "" { target *-*-* } 17 }
// { dg-error "annotation applied to non-defining friend declaration 'decltype.auto." "" { target *-*-* } 18 }
// { dg-error "'static consteval seq S::raw.seq, seq.' is a member function: macros a" "" { target *-*-* } 20 }
// { dg-error "macro 'raw' has not been declared" "" { target *-*-* } 22 }
// { dg-error "'B' is not a base of 'A'" "" { target *-*-* } 29 }
// { dg-error "'A' is not a base of 'B'" "" { target *-*-* } 31 }
// Round 3: S::raw!() means the friend macros of S, of which there are none.
// { dg-error "'S' has no friend macro named 'raw'" "" { target *-*-* } 20 }
