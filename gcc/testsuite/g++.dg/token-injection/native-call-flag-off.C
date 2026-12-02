// X4: std::meta::native_call needs -fnative-call or -fnative-macro-lib=
// { dg-do compile { target c++26 } }
// { dg-additional-options "-ftoken-injection" }

#include <meta>

std::meta::native_result f (const char *);

constexpr auto t = std::meta::native_call (^^f, ^^{ a b }); // { dg-error "is only available with" }
