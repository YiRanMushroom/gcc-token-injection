// Macros of every kind exported from a module interface: raw-token,
// receiver, expression macros (free, friend), operator macros.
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
// expression macros: free, friend
consteval seq twice_impl(seq, seq a) { return ^^{ (\(a)) * 2 }; }
export consteval twice!(int) = twice_impl;
consteval seq neg_impl(seq r, seq a) { if (r.size() == 0) r = a; return ^^{ -(\(r).v) }; }
export struct M { int v;
  friend consteval fneg!(this const M&) = neg_impl; friend consteval fneg_of!(const M&) = neg_impl;
};
// operator macro
export struct W { int v; };
consteval seq inc_impl(seq r, seq) { return ^^{ \(r).v + 1 }; }
export consteval operator++(W, int) = inc_impl;
consteval seq add_impl(seq r, seq a) { return ^^{ (\(r).v * 10 + \(a).v) }; }
export consteval operator+(W, W) = add_impl;
