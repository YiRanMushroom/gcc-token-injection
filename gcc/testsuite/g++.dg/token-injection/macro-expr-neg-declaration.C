// Project form (R6, user decisions 2026-12-02 and 2026-12-04) — errors at the declaration of an expression macro or operator macro: an implementation that is not a consteval function with the macro signature, a missing `= impl`, a body
// PROJECT DESIGN: "consteval name!(parameter-list) = impl;" and
// "consteval operator-function-id(parameter-list) = impl;"; impl is a
// consteval function (token_sequence receiver, token_sequence args).  The
// implementation is checked at the declaration (once it does not depend on
// a template parameter).  The former annotation
// [[=std::meta::macro_expr(^^impl)]] is gone (macro-expr-annotation-neg.C).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto impl(seq, seq args) -> seq { return args; }

// Accepted.
consteval ok1!(int) = impl;
static_assert(ok1!(1) == 1);
struct S {
  friend consteval ok!(S&, int) = impl;
};

// A missing implementation, a body.
consteval nodef!(int);				// { dg-error "expected '= implementation' after the parameters of expression macro 'nodef'" }
consteval body!(int) { return 1; }		// { dg-error "expected '= implementation' after the parameters of expression macro 'body'" }
consteval empty!(int) = ;			// { dg-error "expected the implementation function of expression macro 'empty'" }
consteval extra!(int) = impl + 1;		// { dg-error "expected ';' after the implementation function of expression macro 'extra'" }

// The implementation must be a consteval function callable with
// (token_sequence receiver, token_sequence args).
int not_a_function;
struct T {};
consteval auto one_param(seq args) -> seq { return args; }
consteval auto per_argument(std::meta::token, std::meta::token) -> seq { return ^^{ 0 }; }
consteval auto with_info(std::meta::info, seq) -> seq { return ^^{ 0 }; }
constexpr int not_consteval(seq, seq) { return 0; }
consteval n1!(int) = not_a_function;		// { dg-error "the implementation of expression macro 'n1' is not a 'consteval' function" }
consteval n2!(int) = T;				// { dg-error "the implementation of expression macro 'n2' is not a 'consteval' function" }
consteval n5!(int) = one_param;			// { dg-error "the implementation of expression macro 'n5' is not a 'consteval' function" }
consteval n6!(int, int) = per_argument;		// { dg-error "the implementation of expression macro 'n6' is not a 'consteval' function" }
consteval n7!(int) = with_info;			// { dg-error "the implementation of expression macro 'n7' is not a 'consteval' function" }
consteval n9!(int) = not_consteval;		// { dg-error "the implementation of expression macro 'n9' is not a 'consteval' function" }
consteval n10!(int) = undeclared_impl;		// { dg-error "'undeclared_impl' has not been declared" }

// The same for operator macros.
struct A { int v; };
consteval operator+(A, A) = not_consteval;	// { dg-error "the implementation of operator macro 'operator\\+' is not a 'consteval' function" }
consteval operator-(A, A) = one_param;		// { dg-error "the implementation of operator macro 'operator-' is not a 'consteval' function" }
consteval operator[](this A, int) = with_info;	// { dg-error "the implementation of operator macro 'operator\\\[\\\]' is not a 'consteval' function" }
consteval operator or(A, A) = T;		// { dg-error "the implementation of operator macro 'operator\\|\\|' is not a 'consteval' function" }
consteval operator*(A, A);			// { dg-error "no type" }
consteval operator/(A, A) = default;		// { dg-error "no type" }
// { dg-error "cannot be defaulted" "" { target *-*-* } .-1 }

// A dependent implementation is checked at the instantiation.
template <class U> consteval auto tmpl_impl(seq, seq a) -> seq { return ^^{ (\(a)) }; }
template <class U> constexpr int tmpl_bad = 0;
template <class U>
struct W {
  friend consteval good!(W, int) = tmpl_impl<U>;
};
static_assert(good!(W<int>{}, 3) == 3);

// Not in a block.
void f() {
  consteval in_block!(int) = impl;		// { dg-error "an expression macro is declared at namespace or class scope" }
  consteval operator%(A, A) = impl;		// { dg-error "an operator macro is declared at namespace or class scope" }
}

// An impl may itself be usable as a raw-token macro: it is an ordinary
// function with the macro signature.
static_assert(impl!(7) == 7);

// { dg-prune-output "is the implementation" }
