// P3294R2 §4.2 — the operand of \tokens must be (convertible to) a token sequence
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr auto t1 = ^^{ \tokens(^^int) };              // { dg-error "" }
constexpr auto t2 = ^^{ \tokens(42) };                 // { dg-error "" }
constexpr auto t3 = ^^{ \tokens(std::meta::info{}) };  // { dg-error "" }
constexpr auto t4 = ^^{ \tokens() };                   // { dg-error "" }
constexpr auto t5 = ^^{ \tokens(^^{ a }, ^^{ b }) };   // { dg-error "" }
