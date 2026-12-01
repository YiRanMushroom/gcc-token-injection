// P3294R2 §4.1 — an unpaired opening brace inside a token sequence literal is an error
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

// TODO(diag): the error may be reported here or at end of file.
constexpr auto t3 = ^^{ abc { def };  // { dg-error "" }

