// P3294R2 §4.1/§4.2 — a token sequence literal written inside another one
// DECISION NEEDED: the paper is silent.  Assumed here: the inner `^^{ ... }`
// is plain tokens of the outer literal (it is balanced, so that is always
// possible), and an interpolator inside it belongs to the OUTER literal.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>
using namespace std::literals;

constexpr auto outer = ^^{ constexpr auto inner = ^^{ a b }; };
static_assert(outer != ^^{ a b });

// A literal used inside an interpolator's expression is an ordinary nested
// expression and is evaluated with it.
static_assert(^^{ x \tokens(^^{ y z }) } == ^^{ x y z });
static_assert(^^{ \tokens(^^{ \tokens(^^{ deep }) }) } == ^^{ deep });

// Interpolator inside the inner literal: evaluated by the outer one.
consteval std::meta::info gen(int n) {
  return ^^{ auto t = ^^{ \id("v"sv, n) }; };
}
static_assert(gen(1) == ^^{ auto t = ^^{ v1 }; });
