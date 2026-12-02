// std::meta::set_body and set_initializer: errors.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>

using info = std::meta::info;
using namespace std::meta;

int done() { return 1; }		// { dg-message "defined here" }
consteval { set_body(^^done, ^^{ { return 2; } }); }	// { dg-error "the body of 'int done\\(\\)' has already been parsed" }

int var = 1;				// { dg-message "declared here" }
consteval { set_initializer(^^var, ^^{ = 2 }); }	// { dg-error "the initializer of 'var' has already been parsed" }

consteval { set_body(^^int, ^^{ { } }); }	// { dg-error "'set_body' applies to a function" }
consteval { set_initializer(^^done, ^^{ = 1 }); }	// { dg-error "applies to a variable, a non-static data member or a function parameter" }

consteval decorator_result bad_tokens(info f) {
  set_body(f, ^^{ { return 1 +; } });	// { dg-error "expected primary-expression" }
  // { dg-message "body set here" "" { target *-*-* } .-1 }
  return keep();
}
@bad_tokens int g() { return 0; }

consteval decorator_result not_a_body(info f) {
  set_body(f, ^^{ return 1; });		// { dg-error "must begin with '\{', 'try'" }
  return keep();
}
@not_a_body int h() { return 0; }

consteval decorator_result bad_init(info v) {
  set_initializer(v, ^^{ = ; });	// { dg-error "expected primary-expression" }
  // { dg-error "unexpected token in injected token sequence" "" { target *-*-* } .-1 }
  // { dg-message "initializer set here" "" { target *-*-* } .-2 }
  return keep();
}
@bad_init int bi = 1;

consteval decorator_result paren_init(info v) {
  set_initializer(v, ^^{ (1) });	// { dg-error "must begin with '=' or '\{'" }
  return keep();
}

struct S {
  S() = default;			// { dg-message "declared here" }
  void del() = delete;			// { dg-message "declared here" }
  @paren_init int m = 0;
  consteval { set_body(^^S::S, ^^{ { } }); }	// { dg-error "defined as defaulted" }
  consteval { set_body(^^del, ^^{ { } }); }	// { dg-error "defined as deleted" }
};

void declared();			// { dg-message "needs a function definition" }
consteval { set_body(^^declared, ^^{ { } }); }	// { dg-error "has no definition whose body is still to be parsed" }

void with_param(int p = 1);		// { dg-message "declared here" }
consteval { set_initializer(parameters_of(^^with_param)[0], ^^{ = 2 }); }	// { dg-error "default arguments of 'void with_param\\(int\\)' have already been parsed" }

static_assert((set_body(^^done, ^^{ { } }), true));	// { dg-error "not evaluated from 'consteval' block|non-constant" }

struct Closed { int x = 1; };		// { dg-message "declared here" }
consteval { set_initializer(^^Closed::x, ^^{ = 2 }); }	// { dg-error "has already been parsed \\(its class is complete\\)" }

// { dg-prune-output "in 'constexpr' expansion" }
