// With -ftoken-injection a backslash outside of a token sequence literal
// is diagnosed as before, including after a literal has ended.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr auto t = ^^{ { \(std::meta::reflect_constant(1)) } \(std::meta::reflect_constant(2)) };
constexpr int y = \ 3;		// { dg-error "stray '\\\\' in program" }
int f () { return \ 4; }	// { dg-error "stray '\\\\' in program" }
