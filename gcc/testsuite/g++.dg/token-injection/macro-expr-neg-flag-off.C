// Project form (R6) — without -fproc-macro there are no expression or operator macro declarations: `consteval name!(...) = impl;` and `consteval operator@(...) = impl;` are not recognized (ordinary syntax errors), and there is no `!` call
// PROJECT DESIGN.  The impl is an ordinary consteval function and needs only
// -ftoken-injection.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto twice_impl(seq, seq args) -> seq { return ^^{ (\(args)) * 2 }; }
consteval auto or_impl(seq, seq args) -> seq { return ^^{ true }; }

consteval twice!(int x) = twice_impl;			// { dg-error "'twice' does not name a type" }

struct Bool {
  bool b;
  friend consteval self!(this const Bool&) = twice_impl;	// { dg-error "'self' does not name a type" }
  friend consteval operator or(const Bool&, bool) = or_impl;	// { dg-error "no type|pure specifier|initializer specified" }
};
constexpr Bool x{true};

constexpr int a = twice!(1);				// { dg-error "'twice' was not declared" }
constexpr int b = x.self!();				// { dg-error "no member named 'self'" }
constexpr bool d = x or false;				// { dg-error "used before its definition" }

// { dg-prune-output "expected" }
// { dg-prune-output "used but never defined" }
