// P3294R2 §4.2 — interpolators exist only inside a token sequence literal
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr int x = 1;
constexpr int y = \(x);                           // { dg-error "" }
constexpr std::meta::info z = \tokens(^^{ a });   // { dg-error "" }
