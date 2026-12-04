// Interpolation of class types (user decision 2026-12-02): a class convertible to int only, or to info only explicitly, is not interpolable (2026-12-04: no value tokens; the error says what \( ) takes); an ambiguous conversion to info is the usual ambiguity error
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

using namespace std::meta;

struct to_int {
  int v;
  constexpr operator int() const { return v; }
};
struct explicit_handle {
  info r;
  consteval explicit operator info() const { return r; }
};
struct A { info r; consteval operator info() const { return r; } };
struct B { info r; consteval operator info() const { return r; } };
struct AB : A, B { };

consteval token_sequence f1() { return ^^{ \(to_int{9}) }; }  // { dg-error "takes a token sequence, a token or a reflection, not a value of type 'to_int'" }
consteval token_sequence f2() { return ^^{ \(explicit_handle{^^int}) }; }  // { dg-error "takes a token sequence, a token or a reflection, not a value of type 'explicit_handle'" }
consteval token_sequence f3() { return ^^{ \(AB{{^^int}, {^^long}}) }; }  // { dg-error "called in a constant expression" }
consteval token_sequence f4() { return ^^{ \(static_cast<info>(explicit_handle{^^int})) }; }

constexpr token_sequence r1 = f1();
constexpr token_sequence r2 = f2();
constexpr token_sequence r3 = f3();
static_assert(f4() == ^^{ \(^^int) });

// { dg-error "conversion from 'AB' to 'std::meta::info' is ambiguous" "" { target *-*-* } 0 }
