// PROJECT DESIGN (user decision 2026-12-02): with -fmacro-lookup=lexical
// expression macros and operator macros are not available.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro -fmacro-lookup=lexical" }

#include <meta>

using seq = std::meta::token_sequence;

consteval seq impl(seq r, seq a) { return ^^{ 1 }; }

[[=std::meta::macro_expr(^^impl)]] decltype(auto) em(int) = default; // { dg-error "expression macros are not available with '-fmacro-lookup=lexical'" }
template <class T>
[[=std::meta::macro_expr(^^impl)]] decltype(auto) emt(T) = default; // { dg-error "expression macros are not available" }

struct V {
  int v;
  [[=std::meta::macro_expr(^^impl)]] friend decltype(auto) operator+(V, V) = default; // { dg-error "expression macros are not available" }
  [[=std::meta::macro_expr(^^impl)]] friend decltype(auto) get(const V&) = default; // { dg-error "expression macros are not available" }
};

// Without a raw-token macro of that name nothing is found: no
// argument-dependent lookup.
int f(V x) { return unknown!(x) + x.unknown!(); } // { dg-error "macro 'unknown' has not been declared" }
