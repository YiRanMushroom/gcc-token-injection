// P3294R2 §4.1 — a token sequence literal is a prvalue of type std::meta::info
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <type_traits>

constexpr auto t1 = ^^{ a + b };      // three tokens
static_assert(std::is_same_v<decltype(t1), const std::meta::info>);
static_assert(std::is_same_v<decltype(^^{ a + b }), std::meta::info>);

constexpr std::meta::info t2 = ^^{ int x = 1; };
static_assert(t1 == t1);
static_assert(t1 != t2);
