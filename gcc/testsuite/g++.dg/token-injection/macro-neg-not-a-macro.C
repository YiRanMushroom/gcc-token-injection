// P4380R1 §3, project form (raw-token macro) — what `name!(...)` rejects: names that are not functions with the macro signature (token_sequence receiver, token_sequence args) -> token_sequence
// PROJECT DESIGN (milestones-r1.md, M4).  There is no macro declaration,
// so "not a macro" means: the call `name(^^{ }, ^^{...})` is not a valid constant
// expression of type std::meta::token_sequence.
// DECISION NEEDED: how exact the fixed signature has to be.
// milestones-r1.md says the signature is fixed.  Assumed: the function must
// be callable with two token_sequence arguments and return something
// convertible to token_sequence (so returning a list_builder works, and
// `auto` return types are fine); lambdas, variables and function templates
// are not macros.
// TODO(diag): ideally the error says that `name!(...)` needs a consteval
// function over token sequences, not just "no matching function".
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

int variable = 0;
int plain(int);
struct Type {};
template <class T> struct Tmpl {};
namespace ns {}
enum E { enumerator };

consteval auto identity(seq, seq arg) -> seq { return arg; }

constexpr int a = variable!(1);
constexpr int b = plain!(1);
constexpr int c = Type!(1);
constexpr int d = Tmpl!(1);
constexpr int e = ns!(1);
constexpr int f = enumerator!(1);
constexpr int g = undeclared!(1);
constexpr int h = int!(1);
constexpr int i = 5!(1);

// Without `!` the function is an ordinary function: its arguments are
// expressions, not tokens.
constexpr int j = identity(1);
constexpr int k = identity(^^{ }, ^^{ 1 });
static_assert(identity(^^{ }, ^^{ 1 }) == ^^{ 1 });
static_assert(identity!(1) == 1);

// `!` without a bracket after the name is not an invocation.
constexpr int l = identity! 1;
constexpr int m = identity!;

// Wrong shapes of the function.
consteval auto one_param(seq x) -> seq { return x; }
consteval auto three_params(seq, seq, seq) -> seq { return ^^{ 0 }; }
consteval auto returns_int(seq, seq) -> int { return 0; }
consteval auto takes_ints(int, int) -> seq { return ^^{ 0 }; }
constexpr auto not_consteval(seq, seq x) -> seq { return x; }
constexpr auto lambda = [](seq, seq x) consteval -> seq { return x; };
constexpr int m1 = one_param!(1);
constexpr int m2 = three_params!(1, 2, 3);
constexpr int m3 = returns_int!(1);
constexpr int m4 = takes_ints!(1, 2);
constexpr int m5 = lambda!(1);

// Accepted variations (see the DECISION NEEDED above).
consteval auto deduced(seq, seq x) { return x; }
consteval auto builder(seq, seq x) { auto b = std::meta::list_builder(^^{ + }); b += x; b += x; return b; }
static_assert(deduced!(4) == 4);
static_assert(builder!(4) == 8);

// Expected diagnostics, as the compiler reports them (line numbers are absolute).
// { dg-error "'variable' is not a macro" "" { target *-*-* } 29 }
// { dg-message "a macro is a 'consteval' function callable with '.std::meta::token_seq" "" { target *-*-* } 29 }
// { dg-error "cannot convert 'std::meta::token_sequence' to 'int'" "" { target *-*-* } 30 }
// { dg-message "initializing argument 1 of 'int plain.int.'" "" { target *-*-* } 21 }
// { dg-error "'Type' is not a macro" "" { target *-*-* } 31 }
// { dg-message "a macro is a 'consteval' function callable with '.std::meta::token_seq" "" { target *-*-* } 31 }
// { dg-error "'Tmpl' is not a macro" "" { target *-*-* } 32 }
// { dg-message "a macro is a 'consteval' function callable with '.std::meta::token_seq" "" { target *-*-* } 32 }
// { dg-error "'ns' is not a macro" "" { target *-*-* } 33 }
// { dg-message "a macro is a 'consteval' function callable with '.std::meta::token_seq" "" { target *-*-* } 33 }
// { dg-error "'enumerator' is not a macro" "" { target *-*-* } 34 }
// { dg-message "a macro is a 'consteval' function callable with '.std::meta::token_seq" "" { target *-*-* } 34 }
// { dg-error "macro 'undeclared' has not been declared" "" { target *-*-* } 35 }
// { dg-error "expected primary-expression before 'int'" "" { target *-*-* } 36 }
// { dg-error "expected ',' or ';' before '.' token" "" { target *-*-* } 37 }
// { dg-error "could not convert '1' from 'int' to 'seq' .aka 'std::meta::token_seque" "" { target *-*-* } 41 }
// { dg-error "cannot convert 'seq' .aka 'std::meta::token_sequence'. to 'const int' " "" { target *-*-* } 42 }
// { dg-error "invalid conversion from 'seq ....seq, seq.' .aka 'std::meta::token_seq" "" { target *-*-* } 47 }
// { dg-error "conversion from pointer type 'seq ....seq, seq.' .aka 'std::meta::toke" "" { target *-*-* } 47 }
// { dg-error "invalid conversion from 'seq ....seq, seq.' .aka 'std::meta::token_seq" "" { target *-*-* } 48 }
// { dg-error "conversion from pointer type 'seq ....seq, seq.' .aka 'std::meta::toke" "" { target *-*-* } 48 }
// { dg-error "too many arguments to function 'consteval seq one_param.seq.'" "" { target *-*-* } 57 }
// { dg-message "declared here" "" { target *-*-* } 51 }
// { dg-error "too few arguments to function 'consteval seq three_params.seq, seq, se" "" { target *-*-* } 58 }
// { dg-message "declared here" "" { target *-*-* } 52 }
// { dg-error "could not convert 'returns_int.std::meta::__tokens_literal....  .., st" "" { target *-*-* } 59 }
// { dg-error "cannot convert 'std::meta::token_sequence' to 'int'" "" { target *-*-* } 60 }
// { dg-message "initializing argument 1 of 'consteval seq takes_ints.int, int.'" "" { target *-*-* } 54 }
// { dg-error "'lambda' is not a macro" "" { target *-*-* } 61 }
// { dg-message "a macro is a 'consteval' function callable with '.std::meta::token_seq" "" { target *-*-* } 61 }
