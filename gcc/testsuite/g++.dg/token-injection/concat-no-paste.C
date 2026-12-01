// P3294R2 §4.3 — concatenation keeps token identity; adjacent tokens are never pasted
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr auto t1 = ^^{ abc };
constexpr auto t2 = ^^{ def };
constexpr auto t3 = ^^{ \tokens(t1) \tokens(t2) };
static_assert(t3 != ^^{ abcdef });
static_assert(t3 == ^^{ abc def });

// Same for punctuators and numbers.
constexpr auto gt = ^^{ > };
static_assert(^^{ \tokens(gt) \tokens(gt) } != ^^{ >> });
static_assert(^^{ \tokens(gt) \tokens(gt) } == ^^{ > > });
constexpr auto one = ^^{ 1 };
static_assert(^^{ \tokens(one) \tokens(one) } != ^^{ 11 });
// No whitespace between the interpolators still means two tokens.
static_assert(^^{ \tokens(t1)\tokens(t2) } == ^^{ abc def });
