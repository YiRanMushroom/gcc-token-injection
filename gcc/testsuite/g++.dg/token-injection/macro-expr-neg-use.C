// P4380R1 §3, project form (macro_expr) — errors at a use: an annotated function called without `!`, `!` selecting an unannotated function, an expansion that is not one expression, an impl that throws
// PROJECT DESIGN (milestones-r1.md M8): "input and output can only be
// expressions"; the `!` and the annotation on the selected declaration must
// agree.
// DECISION NEEDED: calling an annotated declaration without `!`, and `!` on an unannotated function selected by overload resolution.
// The milestone text does not state these.  Assumed: both are errors, decided
// on the declaration overload resolution selected.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto id_impl(seq, seq args) -> seq { return args; }
[[=std::meta::macro_expr(^^id_impl)]] decltype(auto) macro_fn(int);
constexpr int plain_fn(int x) { return x; }
static_assert(macro_fn!(1) == 1);

// --- `!` and annotation must agree. ---
constexpr int a = macro_fn(1);                  // annotated, no `!`
constexpr int b = plain_fn!(1);                 // no annotated declaration found: a raw-token invocation of a non-macro
[[=std::meta::macro_expr(^^id_impl)]] decltype(auto) mixed(int);
constexpr int mixed(double) { return -1; }
static_assert(mixed!(1) == 1 and mixed(1.0) == -1);
constexpr int c = mixed!(1.0);                  // selects mixed(double)
constexpr int d = mixed(1);                     // selects mixed(int)
auto pf = &macro_fn;                            // no definition, undeduced return type
static_assert(sizeof(macro_fn!(1)) == sizeof(int));
constexpr auto sz = sizeof(macro_fn(1));

consteval auto self_impl(seq receiver, seq) -> seq { return receiver; }
struct S {
  int v;
  [[=std::meta::macro_expr(^^self_impl)]] decltype(auto) self() const;
  constexpr int value() const { return v; }
};
constexpr S s{3};
static_assert(s.self!().v == 3);
constexpr int e = s.value!();
constexpr S f = s.self();

// --- The expansion must be exactly one expression. ---
consteval auto stmt_impl(seq, seq a) -> seq { return ^^{ if (\(a)) { } }; }
consteval auto decl_impl(seq, seq a) -> seq { return ^^{ int v = \(a); }; }
consteval auto semi_impl(seq, seq a) -> seq { return ^^{ \(a); }; }
consteval auto two_impl(seq, seq a) -> seq { return ^^{ \(a) 1 }; }
consteval auto empty_impl(seq, seq) -> seq { return ^^{ }; }
consteval auto open_impl(seq, seq a) -> seq { return ^^{ (\(a) }; }
consteval auto tail_impl(seq, seq a) -> seq { return ^^{ \(a) + }; }
consteval auto type_impl(seq, seq) -> seq { return ^^{ int }; }
[[=std::meta::macro_expr(^^stmt_impl)]]  decltype(auto) m_stmt(bool);
[[=std::meta::macro_expr(^^decl_impl)]]  decltype(auto) m_decl(int);
[[=std::meta::macro_expr(^^semi_impl)]]  decltype(auto) m_semi(int);
[[=std::meta::macro_expr(^^two_impl)]]   decltype(auto) m_two(int);
[[=std::meta::macro_expr(^^empty_impl)]] decltype(auto) m_empty(int);
[[=std::meta::macro_expr(^^open_impl)]]  decltype(auto) m_open(int);
[[=std::meta::macro_expr(^^tail_impl)]]  decltype(auto) m_tail(int);
[[=std::meta::macro_expr(^^type_impl)]]  decltype(auto) m_type(int);
void g() {
  m_stmt!(true);                                // a statement, even in statement position
  m_decl!(1);
  m_semi!(1);
  int h = m_two!(1);
  int i = m_empty!(1);
  int j = m_open!(1);                           // cannot borrow the `)` below
  int k = m_tail!(1) 2;                         // cannot borrow the `2` (a raw-token macro could)
  m_type!(1) l = 0;
}
// Not in a position that wants a declaration.
macro_fn!(1);

// --- Arguments. ---
// With an annotated declaration found, arguments that are not expressions
// leave only the raw-token path, and `macro_fn` is not a raw-token macro.
int v1 = macro_fn!(int);
int v2 = macro_fn!(1 +);
int v3 = macro_fn!();                           // parses; no macro_fn() is viable
int v4 = macro_fn!(1, 2);
// DECISION NEEDED: a braced-init-list argument, `f!({1, 2, 3})`.
// A call `f({1, 2, 3})` is valid although `{1, 2, 3}` is not an expression.
// Assumed: accepted for selection, as in a call; the impl gets the tokens.
struct Agg { int a, b; };
consteval auto agg_impl(seq, seq args) -> seq { return ^^{ ::Agg \(args) .b }; }
[[=std::meta::macro_expr(^^agg_impl)]] decltype(auto) second_of(Agg);
static_assert(second_of!({1, 2}) == 2);

// --- The impl fails. ---
consteval auto throwing_impl(seq, seq) -> seq { throw "not supported"; }
[[=std::meta::macro_expr(^^throwing_impl)]] decltype(auto) thrower(int);
int t = thrower!(1);

// TODO(diag): "macro_fn is declared macro_expr; write macro_fn!(...)"; for
// expansion errors, point into the impl's literal and add a note at the use.

// { dg-error "'decltype.auto. macro_fn.int.' is an expression macro: write 'macro_fn" "" { target *-*-* } 21 }
// { dg-error "cannot convert 'std::meta::token_sequence' to 'int'" "" { target *-*-* } 22 }
// { dg-error "'mixed!' selects 'constexpr int mixed.double.', which is not an expres" "" { target *-*-* } 26 }
// { dg-error "'decltype.auto. mixed.int.' is an expression macro: write 'mixed!....." "" { target *-*-* } 27 }
// { dg-error "'decltype.auto. macro_fn.int.' is an expression macro: write 'macro_fn" "" { target *-*-* } 28 }
// { dg-error "'decltype.auto. macro_fn.int.' is an expression macro: write 'macro_fn" "" { target *-*-* } 30 }
// { dg-error "'value!' selects 'constexpr int S::value.. const', which is not an exp" "" { target *-*-* } 40 }
// { dg-error "'decltype.auto. S::self.. const' is an expression macro: write 'self!." "" { target *-*-* } 41 }
// { dg-message "in expansion of macro 'm_stmt'" "" { target *-*-* } 61 }
// { dg-error "expected primary-expression before 'if'" "" { target *-*-* } 44 }
// { dg-error "unexpected token in injected token sequence" "" { target *-*-* } 44 }
// { dg-message "in expansion of macro 'm_decl'" "" { target *-*-* } 62 }
// { dg-error "expected primary-expression before 'int'" "" { target *-*-* } 45 }
// { dg-error "unexpected token in injected token sequence" "" { target *-*-* } 45 }
// { dg-message "in expansion of macro 'm_semi'" "" { target *-*-* } 63 }
// { dg-error "unexpected token in injected token sequence" "" { target *-*-* } 46 }
// { dg-message "in expansion of macro 'm_two'" "" { target *-*-* } 64 }
// { dg-error "unexpected token in injected token sequence" "" { target *-*-* } 47 }
// { dg-error "the expansion of macro 'm_empty' is empty where an expression is expec" "" { target *-*-* } 65 }
// { dg-message "in expansion of macro 'm_open'" "" { target *-*-* } 66 }
// { dg-error "expected '.' at end of input" "" { target *-*-* } 66 }
// { dg-message "in expansion of macro 'm_tail'" "" { target *-*-* } 67 }
// { dg-error "expected primary-expression at end of input" "" { target *-*-* } 50 }
// { dg-message "in expansion of macro 'm_type'" "" { target *-*-* } 68 }
// { dg-error "expected primary-expression before 'int'" "" { target *-*-* } 51 }
// { dg-error "unexpected token in injected token sequence" "" { target *-*-* } 51 }
// { dg-message "in expansion of macro 'macro_fn'" "" { target *-*-* } 71 }
// { dg-error "expected unqualified-id before numeric constant" "" { target *-*-* } 71 }
// { dg-error "expected primary-expression before 'int'" "" { target *-*-* } 76 }
// { dg-error "expected '.' to end the arguments of expression macro 'macro_fn'" "" { target *-*-* } 76 }
// { dg-error "expected primary-expression before '.' token" "" { target *-*-* } 77 }
// { dg-error "no matching function for call to 'macro_fn..'" "" { target *-*-* } 78 }
// { dg-error "no matching function for call to 'macro_fn.int, int.'" "" { target *-*-* } 79 }
// { dg-error "uncaught exception '.const char...not supported.'" "" { target *-*-* } 91 }
