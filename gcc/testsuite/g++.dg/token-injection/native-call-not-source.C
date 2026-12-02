// X4: the argument of native_call is passed as source_text_of: it has to
// be one piece of source text (user decision 2026-12-02).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fnative-call" }

#include <meta>

using std::meta::native_call;

std::meta::native_result f (const char *);
constexpr auto x = ^^{ x };

constexpr auto t1 = native_call (^^f, ^^{ a \(x) }); // { dg-error "the token sequence is not one piece of source text" }
constexpr auto t2 = native_call (^^f, ^^{ a } + ^^{ b }); // { dg-error "the token sequence is not one piece of source text" }
constexpr auto t3 = native_call (^^f, std::meta::tokenize ("a")); // { dg-error "the token sequence is not one piece of source text" }
