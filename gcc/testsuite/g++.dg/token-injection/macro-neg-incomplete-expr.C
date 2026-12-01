// P4380R1 §3, project form (raw-token macro) — an expansion in expression position that does not parse there
// PROJECT DESIGN (milestones-r1.md, M4): the returned tokens are parsed in
// place, together with the tokens around the invocation (that is what makes
// `id!(1 + 2) * 3` equal 7, precedence-pitfall.C).  So an expansion is not
// required to be one complete expression; it is wrong only if the resulting
// token stream does not parse.
// DECIDED (user, 2026-12-02): expansions are spliced into the token stream
// like C macros.  There is no bracket-balance rule for ( and [: an expansion
// is wrong only if the resulting token stream does not parse.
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

// Bracket balance: all three are valid (pure token substitution).
consteval auto open_paren(seq, seq) -> seq { return ^^{ ( 1 + }; }
consteval auto close_paren(seq, seq) -> seq { return ^^{ ) }; }
consteval auto crossing(seq, seq) -> seq { return ^^{ 1 ) + ( 2 }; }
constexpr int j = open_paren!() 2 );
constexpr int k = ( 1 close_paren!();
constexpr int l = (crossing!());

// Expected diagnostics, as the compiler reports them (line numbers are absolute).

// { dg-message "in expansion of macro 'half'" "" { target *-*-* } 24 }
// { dg-error "expected primary-expression before ';' token" "" { target *-*-* } 24 }
// { dg-message "in expansion of macro 'stmt'" "" { target *-*-* } 25 }
// { dg-error "expected unqualified-id before '.' token" "" { target *-*-* } 25 }
// { dg-error "expected primary-expression before ';' token" "" { target *-*-* } 26 }
// { dg-message "in expansion of macro 'declaration'" "" { target *-*-* } 27 }
// { dg-error "expected primary-expression before 'int'" "" { target *-*-* } 21 }
// { dg-message "in expansion of macro 'raw'" "" { target *-*-* } 28 }
// { dg-error "expected primary-expression before ';' token" "" { target *-*-* } 28 }
