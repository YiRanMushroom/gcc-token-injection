// std::meta::set_body and set_initializer: errors.  From a consteval block
// any target is now refused first ("can change only the declaration being
// decorated"); the other diagnostics are checked from the target's own
// decorators where they can still occur.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>

using info = std::meta::info;
using namespace std::meta;

int done() { return 1; }		// { dg-message "declared here" }
consteval { set_body(^^done, ^^{ { return 2; } }); }	// { dg-error "'set_body' can change only the declaration being decorated" }

int var = 1;				// { dg-message "declared here" }
consteval { set_initializer(^^var, ^^{ = 2 }); }	// { dg-error "'set_initializer' can change only the declaration being decorated" }

// The kind of the target is checked first.
consteval { set_body(^^int, ^^{ { } }); }	// { dg-error "'set_body' applies to a function" }
consteval { set_initializer(^^done, ^^{ = 1 }); }	// { dg-error "'set_initializer' applies to a variable, a non-static data member or a function parameter" }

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
  consteval { set_body(^^S::S, ^^{ { } }); }	// { dg-error "'set_body' can change only the declaration being decorated" }
  consteval { set_body(^^del, ^^{ { } }); }	// { dg-error "'set_body' can change only the declaration being decorated" }
};

void declared();			// { dg-message "declared here" }
consteval { set_body(^^declared, ^^{ { } }); }	// { dg-error "'set_body' can change only the declaration being decorated" }

void with_param(int p = 1);		// { dg-message "declared here" }
consteval { set_initializer(parameters_of(^^with_param)[0], ^^{ = 2 }); }	// { dg-error "'set_initializer' can change only the declaration being decorated" }

static_assert((set_body(^^done, ^^{ { } }), true));	// { dg-error "not evaluated from 'consteval' block|non-constant" }

struct Closed { int x = 1; };		// { dg-message "declared here" }
consteval { set_initializer(^^Closed::x, ^^{ = 2 }); }	// { dg-error "'set_initializer' can change only the declaration being decorated" }

// { dg-prune-output "in 'constexpr' expansion" }
