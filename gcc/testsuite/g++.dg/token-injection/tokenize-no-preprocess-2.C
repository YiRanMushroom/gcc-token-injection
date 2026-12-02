// Text made at compile time has no preprocessor directives: a # is a
// token that C++ does not have.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
#include <meta>
constexpr auto bad = std::meta::tokenize("#define X 1\n x");
// { dg-excess-errors "stray # in program" }
