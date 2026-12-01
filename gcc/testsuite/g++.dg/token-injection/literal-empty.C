// P3294R2 §4.1/§4.2 — the empty token sequence is valid and is the identity for \tokens
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr auto e1 = ^^{ };
constexpr auto e2 = ^^{};
constexpr auto e3 = ^^{ /* only a comment */ };
static_assert(e1 == e2);
static_assert(e1 == e3);

constexpr auto a = ^^{ a };
static_assert(^^{ \tokens(e1) \tokens(a) \tokens(e1) } == a);
static_assert(^^{ \tokens(e1) } == e1);
static_assert(a != e1);
