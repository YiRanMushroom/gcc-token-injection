// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// Test using enum.  [enum.udecl] makes it equivalent to using-declarations,
// so reflecting an enumerator through it is ill-formed ([expr.reflect]).

enum class Color { R, G, B };
struct S { using enum Color; };

static_assert (^^S::R != ^^S::G);	// { dg-error "cannot be applied to a using-declaration" }
static_assert (^^S::R != ^^Color::R);	// { dg-error "cannot be applied to a using-declaration" }
static_assert ([:^^Color::R:] == S::R);
