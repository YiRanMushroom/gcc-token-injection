// P3294R2 §4.2 — parentheses are mandatory on every interpolator; a stray backslash is an error
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr int x = 1;
constexpr auto ts = ^^{ a };

constexpr auto t1 = ^^{ \x };          // { dg-error "" }
constexpr auto t2 = ^^{ \ (x) \ };     // { dg-error "" }
constexpr auto t3 = ^^{ \id };         // { dg-error "" }
constexpr auto t4 = ^^{ \tokens ts };  // { dg-error "" }
constexpr auto t5 = ^^{ \unknown(x) }; // { dg-error "" }
