// Macros of every kind exported from a module interface: raw-token,
// receiver, macro_expr (free, friend), operator macros.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro" }

module;
#include <meta>
export module mac;
// { dg-module-cmi mac }
export using seq = std::meta::token_sequence;
using namespace std::meta;

// raw-token macro
export consteval seq sq(seq, seq a) { return ^^{ ((\(a)) * (\(a))) }; }
// receiver macro
export consteval seq getv(seq r, seq) { return ^^{ \(r).v }; }
// macro_expr: free function, friend, member
consteval seq twice_impl(seq, seq a) { return ^^{ (\(a)) * 2 }; }
export [[=std::meta::macro_expr(^^twice_impl)]] decltype(auto) twice(int) = default;
consteval seq neg_impl(seq r, seq a) { if (r.size() == 0) r = a; return ^^{ -(\(r).v) }; }
export struct M { int v;
  [[=std::meta::macro_expr(^^neg_impl)]] friend decltype(auto) fneg(const M&) = default;
};
// operator macro
export struct W { int v; };
consteval seq inc_impl(seq r, seq) { return ^^{ \(r).v + 1 }; }
export [[=std::meta::macro_expr(^^inc_impl)]] decltype(auto) operator++(W, int) = default;
consteval seq add_impl(seq r, seq a) { return ^^{ (\(r).v * 10 + \(a).v) }; }
export [[=std::meta::macro_expr(^^add_impl)]] decltype(auto) operator+(W, W) = default;
