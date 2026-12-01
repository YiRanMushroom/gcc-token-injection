// P4380R1 §3.6, project form (raw-token macro) — an expansion in declaration position that does not form declarations
// PROJECT DESIGN (milestones-r1.md, M4): the returned tokens are parsed in
// place as declarations together with the tokens that follow the invocation,
// so a missing final `;` can be supplied after the invocation
// (macro-stmt-position.C).
// DECISION NEEDED: bracket balance of an expansion.
// Assumed (see neg-incomplete-expr.C): an expansion can neither leave a
// bracket open nor close one it did not open.
// TODO(diag): where these errors are reported (inside the literal, with a
// note at the invocation, as §2.11 shows for queue_injection) is assumed.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto half_decl(seq, seq) -> seq { return ^^{ int a }; }
consteval auto expr(seq, seq) -> seq { return ^^{ 1 + 2 }; }
consteval auto open_fn(seq, seq) -> seq { return ^^{ int f() ( }; }
consteval auto close_paren(seq, seq) -> seq { return ^^{ ) }; }

half_decl!();         // `int a` `;`
static_assert(sizeof(a) == sizeof(int));
namespace other { half_decl!() = 5; }   // `int a = 5;`: the tokens after the invocation continue the declaration

expr!();

struct S {
  open_fn!();
};

void g(int close_paren!();

// Expected diagnostics, as the compiler reports them (line numbers are absolute).
// { dg-message "in expansion of macro 'half_decl'" "" { target *-*-* } 25 }
// { dg-error "expected initializer at end of input" "" { target *-*-* } 18 }
// { dg-error "expected unqualified-id before '=' token" "" { target *-*-* } 25 }
// { dg-message "in expansion of macro 'expr'" "" { target *-*-* } 27 }
// { dg-error "expected unqualified-id before numeric constant" "" { target *-*-* } 19 }
// { dg-message "in expansion of macro 'open_fn'" "" { target *-*-* } 30 }
// { dg-error "expected identifier before ';' token" "" { target *-*-* } 30 }
// { dg-error "expected '.' before ';' token" "" { target *-*-* } 30 }
// { dg-message "to match this '.'" "" { target *-*-* } 20 }
// { dg-error "'f' declared as function returning a function" "" { target *-*-* } 20 }
// { dg-error "expected ',' or '...' before '.' token" "" { target *-*-* } 33 }
// { dg-error "expected '.' before ';' token" "" { target *-*-* } 33 }
