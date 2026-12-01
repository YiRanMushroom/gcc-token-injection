// P3294R2 §4.2 — a token sequence expression is a constant expression only if its
// interpolated expressions are
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

int n = 3;
constexpr auto t = ^^{ int x = \(n); };  // { dg-message "in 'constexpr' expansion" }
// { dg-error "'n' is not usable in a constant expression" "" { target *-*-* } 0 }
