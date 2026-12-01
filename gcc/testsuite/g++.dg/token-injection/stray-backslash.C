// A backslash is still a stray character without -ftoken-injection.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }

constexpr int x = 1;
constexpr int y = \(x);		// { dg-error "stray '\\\\' in program" }
constexpr auto z = ^^{ \(x) };	// { dg-error "stray '\\\\' in program" }
// { dg-error "cannot be applied|expected" "" { target *-*-* } .-1 }
