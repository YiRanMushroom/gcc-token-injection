// P3294R2 §4.6 — __report_tokens requires a token sequence
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

consteval {
  __report_tokens(^^int);   // { dg-error "" }
}

consteval {
  __report_tokens(42);      // { dg-error "" }
}
