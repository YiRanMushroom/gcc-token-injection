// Multi-level interpolation: errors.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
#include <meta>
using seq = std::meta::token_sequence;

constexpr int v = 1;
// More levels than literals.
constexpr seq a = ^^{ \^(v) };		// { dg-error "this interpolator belongs to the literal 1 level outward, but only 0 literals enclose the one it is in" }
constexpr seq b = ^^{ ^^{ \^^(v) } };	// { dg-error "this interpolator belongs to the literal 2 levels outward, but only 1 literal encloses the one it is in" }
// { dg-message "each '\\^' after the backslash goes one literal outward" "" { target *-*-* } .-2 }

// The levels are counted where the tokens are finally parsed: this macro
// puts its argument into a literal of its own, and the generated function
// is where the argument's interpolator is parsed.
consteval seq make(seq, seq body) {
  return ^^{ consteval seq made() { return \(body); } };
}
make!(^^{ 1 + \^(v) })			// { dg-error "this interpolator belongs to the literal 1 level outward, but only 0 literals enclose the one it is in" }
// { dg-message "the tokens come from the expansion of macro 'make'" "" { target *-*-* } .-1 }

// A name that is not found in an outward interpolator: the hint.
consteval seq wrong() {
  return ^^{ ^^{ \^(nosuch) } };	// { dg-error "'nosuch' was not declared in this scope" }
  // { dg-message "if a name is not found, the tokens may have been put into a further token sequence literal" "" { target *-*-* } .-1 }
}
// { dg-prune-output "in expansion of macro" }
