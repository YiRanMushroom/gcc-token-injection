// User decision 2026-12-04: the annotation form [[=std::meta::macro_expr(^^impl)]] of expression and operator macros is removed.  std::meta::macro_expr does not exist, and an annotation of a class of that name is an ordinary annotation: the function is not a macro.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto impl(seq, seq args) -> seq { return args; }

[[=std::meta::macro_expr(^^impl)]] decltype(auto) a(int) = default;	// { dg-error "'macro_expr' is not a member of 'std::meta'" }
// { dg-error "cannot be defaulted" "" { target *-*-* } .-1 }

struct macro_expr { std::meta::info impl; };
[[=macro_expr(^^impl)]] decltype(auto) b(int) = default;		// { dg-error "cannot be defaulted" }
[[=macro_expr(^^impl)]] int c(int);
static_assert(annotations_of(^^c).size() == 1);
static_assert(type_of(annotations_of(^^c)[0]) == ^^const macro_expr);
int x = c!(1);								// { dg-error "" }

struct V { int v; };
[[=macro_expr(^^impl)]] int operator+(V, V);
int y = (V{1} + V{2});	// an ordinary call of the declared operator+

// No annotation is attached to a macro declared with the new syntax.
consteval m!(int) = impl;
static_assert(m!(5) == 5);
