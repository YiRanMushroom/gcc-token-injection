// P4380R1 §3, project form (raw-token macro) — an expansion in expression position that does not parse there
// PROJECT DESIGN (milestones-r1.md, M4): the returned tokens are parsed in
// place, together with the tokens around the invocation (that is what makes
// `id!(1 + 2) * 3` equal 7, precedence-pitfall.C).  So an expansion is not
// required to be one complete expression; it is wrong only if the resulting
// token stream does not parse.
// DECISION NEEDED: bracket balance of an expansion.
// The paper states a rule only for mem-initializer-lists (§3.13).  Assumed:
// an expansion may not leave a ( [ { open for the following tokens to close,
// nor close one that the surrounding code opened, even though pure token
// substitution would allow both.  The last block depends on this.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto raw(seq, seq e) -> seq { return e; }
consteval auto half(seq, seq) -> seq { return ^^{ 1 + }; }
consteval auto stmt(seq, seq) -> seq { return ^^{ 1; }; }
consteval auto nothing(seq, seq) -> seq { return ^^{ }; }
consteval auto declaration(seq, seq) -> seq { return ^^{ int x = 1; }; }

// Errors under any reading.
constexpr int a = half!();
constexpr int b = stmt!() + 1;
constexpr int c = nothing!();
constexpr int e = declaration!();
constexpr int f = raw!(1 +);

// Consequences of in-place parsing: these are valid.
constexpr int g = half!() 2;           // 1 + 2
static_assert(g == 3);
constexpr int h = nothing!() + 1;      // unary plus
static_assert(h == 1);
constexpr int i = nothing!() 4;
static_assert(i == 4);

// Bracket balance (the DECISION NEEDED above).
consteval auto open_paren(seq, seq) -> seq { return ^^{ ( 1 + }; }
consteval auto close_paren(seq, seq) -> seq { return ^^{ ) }; }
consteval auto crossing(seq, seq) -> seq { return ^^{ 1 ) + ( 2 }; }
constexpr int j = open_paren!() 2 );
constexpr int k = ( 1 close_paren!();
constexpr int l = (crossing!());

// Expected diagnostics, as the compiler reports them (line numbers are absolute).
// { dg-message "in expansion of macro 'half'" "" { target *-*-* } 26 }
// { dg-error "expected primary-expression at end of input" "" { target *-*-* } 20 }
// { dg-message "in expansion of macro 'stmt'" "" { target *-*-* } 27 }
// { dg-error "unexpected token in injected token sequence" "" { target *-*-* } 21 }
// { dg-error "the expansion of macro 'nothing' is empty where an expression is expec" "" { target *-*-* } 28 }
// { dg-message "in expansion of macro 'declaration'" "" { target *-*-* } 29 }
// { dg-error "expected primary-expression before 'int'" "" { target *-*-* } 23 }
// { dg-error "unexpected token in injected token sequence" "" { target *-*-* } 23 }
// { dg-message "in expansion of macro 'raw'" "" { target *-*-* } 30 }
// { dg-error "expected primary-expression at end of input" "" { target *-*-* } 30 }
// { dg-message "in expansion of macro 'half'" "" { target *-*-* } 33 }
// { dg-error "non-constant condition for static assertion" "" { target *-*-* } 34 }
// { dg-error "the expansion of macro 'nothing' is empty where an expression is expec" "" { target *-*-* } 35 }
// { dg-error "non-constant condition for static assertion" "" { target *-*-* } 36 }
// { dg-error "the expansion of macro 'nothing' is empty where an expression is expec" "" { target *-*-* } 37 }
// { dg-error "non-constant condition for static assertion" "" { target *-*-* } 38 }
// { dg-message "in expansion of macro 'open_paren'" "" { target *-*-* } 44 }
// { dg-error "expected primary-expression at end of input" "" { target *-*-* } 41 }
// { dg-error "expected '.' at end of input" "" { target *-*-* } 41 }
// { dg-message "to match this '.'" "" { target *-*-* } 41 }
// { dg-error "expected '.' before 'close_paren'" "" { target *-*-* } 45 }
// { dg-message "in expansion of macro 'crossing'" "" { target *-*-* } 46 }
// { dg-error "unexpected token in injected token sequence" "" { target *-*-* } 43 }
