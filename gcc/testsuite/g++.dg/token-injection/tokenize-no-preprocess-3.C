// Text made at compile time is only lexed: no diagnostics of the
// preprocessor (__VA_ARGS__ outside of a variadic macro), and what the
// lexer says is said where the text is made.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
#include <meta>
static_assert(std::meta::tokenize("__VA_ARGS__ __LINE__ __VA_OPT__").size() == 3);
constexpr auto bad = std::meta::tokenize("\"abc");	// { dg-error "missing terminating \" character" }
// { dg-prune-output "in 'constexpr' expansion" }
