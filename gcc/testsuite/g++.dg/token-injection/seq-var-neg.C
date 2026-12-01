// Project design (user decision 2026-12-01): `name!` with a token sequence variable — what is not accepted
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

constexpr auto two = ^^{ (1 + 1) };
constexpr auto empty = ^^{ };
constexpr auto half = ^^{ 1 + };
constexpr auto stmts = ^^{ int k = 0; ++k; };
constexpr auto op = ^^{ + 1 };

// In an expression the tokens are one complete expression.
int e1 = empty!;
int e2 = half! 2;
int e3 = stmts!;
int e4 = 1 op!;                                 // not at the start of an operand: no token pasting
int ok1 = empty! 5;                             // likewise

// Only variables of type token_sequence.
constexpr int number = 1;
int e5 = number!;
consteval auto fn(seq, seq) -> seq { return ^^{ 1 }; }
int e6 = fn!;                                   // a macro needs its brackets
int e7 = nothing!;

// `name!(...)`: the variable is expanded, the brackets are what follows.
int e8 = two!(1);                               // (1 + 1)(1)

// Statement position: the token after `!` decides (M7's list).
void statements() {
  int v = 0;
  two! * 3;                                     // `*` is not in the list: statements `(1 + 1)` and `* 3;`
  stmts!
  stmts!                                        // k again
  v = two!;
}

// Member-declaration position takes member-declarations.
struct M {
  two!
};

// In a template, a value that depends on a template parameter.
template <int N>
consteval auto make() -> seq { return ^^{ \(N) }; }
template <int N>
struct T {
  static constexpr auto dep = make<N>();
  static constexpr auto fixed = ^^{ 3 };
  static constexpr int a = fixed!;
  static constexpr int b = dep!;
  dep!
};
template <int N>
int f() {
  constexpr auto local = make<N>();
  return local!;
}

// { dg-error "the token sequence 'empty' is empty where an expression is expected" "" { target *-*-* } 16 }
// { dg-message "in expansion of macro 'half'" "" { target *-*-* } 17 }
// { dg-error "expected primary-expression at end of input" "" { target *-*-* } 11 }
// { dg-message "in expansion of macro 'stmts'" "" { target *-*-* } 18 }
// { dg-error "expected primary-expression before 'int'" "" { target *-*-* } 12 }
// { dg-error "unexpected token in injected token sequence" "" { target *-*-* } 12 }
// { dg-error "expected ',' or ';' before 'op'" "" { target *-*-* } 19 }
// { dg-error "the token sequence 'empty' is empty where an expression is expected" "" { target *-*-* } 20 }
// { dg-error "expected ',' or ';' before '!' token" "" { target *-*-* } 24 }
// { dg-error "invalid conversion from 'seq ....seq, seq.' .aka 'std::meta::token_seq" "" { target *-*-* } 26 }
// { dg-error "taking address of an immediate function 'consteval seq fn.seq, seq.'" "" { target *-*-* } 26 }
// { dg-error "expected ',' or ';' before '!' token" "" { target *-*-* } 26 }
// { dg-error "'nothing' was not declared in this scope" "" { target *-*-* } 27 }
// { dg-error "'.1 . 1.' cannot be used as a function" "" { target *-*-* } 30 }
// { dg-message "in expansion of macro 'two'" "" { target *-*-* } 35 }
// { dg-error "expected ';' at end of input" "" { target *-*-* } 9 }
// { dg-error "invalid type argument of unary '.' .have 'int'." "" { target *-*-* } 35 }
// { dg-message "in expansion of macro 'stmts'" "" { target *-*-* } 37 }
// { dg-error "redeclaration of 'int k'" "" { target *-*-* } 12 }
// { dg-message "in expansion of macro 'two'" "" { target *-*-* } 43 }
// { dg-error "expected unqualified-id before numeric constant" "" { target *-*-* } 9 }
// { dg-error "expected '.' before numeric constant" "" { target *-*-* } 9 }
// { dg-error "'dep!': the value of 'T<N>::dep' depends on a template parameter; expa" "" { target *-*-* } 54 }
// { dg-error "'dep!': the value of 'T<N>::dep' depends on a template parameter; expa" "" { target *-*-* } 55 }
// { dg-error "'local!': the value of 'local' depends on a template parameter; expand" "" { target *-*-* } 60 }
