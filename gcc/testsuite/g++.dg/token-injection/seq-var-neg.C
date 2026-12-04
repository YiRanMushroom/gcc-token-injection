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

// Spliced (2026-12-02): the tokens replace `name!` in the token stream; only
// what does not parse in place is an error.
int e1 = empty!;
int e2 = half! 2;
int e3 = stmts!;
int e4 = 1 op!;                                 // 1 + 1
int ok1 = empty! 5;                             // 5

// Only variables of type token_sequence.
constexpr int number = 1;
int e5 = number!;
consteval auto fn(seq, seq) -> seq { return ^^{ 1 }; }
int e6 = fn!;                                   // fn!()
int e7 = nothing!;

// `name!(...)`: the variable is expanded, the brackets are what follows.
int e8 = two!(1);                               // (1 + 1)(1)

// Statement position: the token after `!` decides (M7's list).
void statements() {
  int v = 0;
  two! * 3;                                     // (1 + 1) * 3;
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
consteval auto make() -> seq { return ^^{ \(std::meta::reflect_constant(N)) }; }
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

// { dg-error "expected primary-expression before ';' token" "" { target *-*-* } 17 }
// { dg-message "in expansion of macro 'stmts'" "" { target *-*-* } 19 }
// { dg-error "expected primary-expression before 'int'" "" { target *-*-* } 12 }
// { dg-error "expected unqualified-id before '..' token" "" { target *-*-* } 12 }
// { dg-error "expected ',' or ';' before '!' token" "" { target *-*-* } 25 }
// { dg-error "'nothing' was not declared in this scope" "" { target *-*-* } 28 }
// { dg-error "'.1 . 1.' cannot be used as a function" "" { target *-*-* } 31 }
// { dg-message "in expansion of macro 'stmts'" "" { target *-*-* } 38 }
// { dg-error "redeclaration of 'int k'" "" { target *-*-* } 12 }
// { dg-message "in expansion of macro 'two'" "" { target *-*-* } 44 }
// { dg-error "expected unqualified-id before numeric constant" "" { target *-*-* } 9 }
// { dg-error "expected '.' before numeric constant" "" { target *-*-* } 9 }
// { dg-error "'dep!': the value of 'T<N>::dep' depends on a template parameter; expa" "" { target *-*-* } 55 }
// { dg-error "'dep!': the value of 'T<N>::dep' depends on a template parameter; expa" "" { target *-*-* } 56 }
// Round 3: `local!` in f waits for the instantiation with the rest of
// its block, where the value is known (seq-var-in-template.C).
