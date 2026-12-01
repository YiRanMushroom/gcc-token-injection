// X4: std::meta::native_call without a library; -fnative-call implies
// -ftoken-injection
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fnative-call" }

#include <meta>
#include <string_view>

std::string_view f (std::string_view);

constexpr auto t = std::meta::native_call (^^f, ^^{ a b }); // { dg-error "no native macro library is loaded" }

// The declaration alone is fine, and so is a call that is never evaluated.
consteval std::meta::token_sequence
g ()
{
  return std::meta::native_call (^^f, ^^{ });
}
