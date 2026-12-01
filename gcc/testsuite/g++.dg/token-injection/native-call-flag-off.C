// X4: std::meta::native_call needs -fnative-call or -fnative-macro-lib=
// { dg-do compile { target c++26 } }
// { dg-additional-options "-ftoken-injection" }

#include <meta>
#include <string_view>

std::string_view f (std::string_view);

constexpr auto t = std::meta::native_call (^^f, ^^{ a b }); // { dg-error "is only available with" }
