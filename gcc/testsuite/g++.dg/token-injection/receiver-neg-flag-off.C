// P4380R1 §3.10, project form (receiver macro) — obj.name!(...) and ptr->name!(...) are recognised only with -fproc-macro
// PROJECT DESIGN.  The functions themselves are ordinary consteval functions
// and need only -ftoken-injection; the `!` syntax needs -fproc-macro.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

consteval auto twice(std::meta::token_sequence receiver, std::meta::token_sequence)
    -> std::meta::token_sequence {
  return ^^{ ((\(receiver)).m * 2) };
}

struct S { int m; };
constexpr S x{1};
constexpr const S* p = &x;

// Calling the function directly is fine without the flag.
static_assert(twice(^^{ x }, ^^{ }) == ^^{ ((x).m * 2) });

constexpr int a = x.twice!();
constexpr int b = p->twice!();
constexpr int c = x.m!();
constexpr int d = twice!(x);

// { dg-error "'const struct S' has no member named 'twice'" "" { target *-*-* } 21 }
// { dg-error "'const struct S' has no member named 'twice'" "" { target *-*-* } 22 }
// { dg-error "expected ',' or ';' before '!' token" "" { target *-*-* } 23 }
// { dg-error "invalid conversion from 'std::meta::token_sequence ....std::meta::toke" "" { target *-*-* } 24 }
// { dg-error "conversion from pointer type 'std::meta::token_sequence ....std::meta:" "" { target *-*-* } 24 }
