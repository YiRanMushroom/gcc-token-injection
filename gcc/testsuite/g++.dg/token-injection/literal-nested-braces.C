// P3294R2 §4.1 — balanced nested braces are part of the sequence; the outer pair is not
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr auto t1 = ^^{ struct S { int x; void f() { { } } }; };
constexpr auto t2 = ^^{ { } };
constexpr auto t3 = ^^{ };

static_assert(t1 == ^^{ struct S { int x; void f() { { } } }; });
static_assert(t2 != t3);          // t2 holds two tokens, t3 holds none
static_assert(t2 == ^^{{}});
