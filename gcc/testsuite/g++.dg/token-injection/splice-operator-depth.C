// An operator macro whose expansion selects itself again is stopped by
// the expansion depth limit.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
#include <meta>
using seq = std::meta::token_sequence;

struct R { int v; };
consteval seq rec_impl(seq r, seq a) { return ^^{ \(r) * \(a) }; }
[[=std::meta::macro_expr(^^rec_impl)]] decltype(auto) operator*(R, R) = default;
R rr = R{1} * R{2};
// { dg-error "macro expansions nested more than 256 deep" "" { target *-*-* } 9 }
// { dg-prune-output "in expansion of" }
// { dg-prune-output "skipping" }
