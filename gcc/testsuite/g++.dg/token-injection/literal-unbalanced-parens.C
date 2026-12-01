// P3294R2 §4.1 — parentheses and square brackets need not be balanced; code need not be meaningful
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr auto t2 = ^^{ a += ( };
constexpr auto t3 = ^^{ ) ] [ ( };
constexpr auto t4 = ^^{ f(1, };
constexpr auto t5 = ^^{ [[ };
constexpr auto t6 = ^^{ < > >> :: -> ... };

static_assert(t2 != t3);
static_assert(t4 == ^^{ f ( 1 , });
