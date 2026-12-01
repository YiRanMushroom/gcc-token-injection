// -ftoken-injection implies -freflection.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-ftoken-injection" }

#include <meta>

#ifndef __cpp_impl_token_injection
#error "__cpp_impl_token_injection not defined"
#endif
#ifndef __cpp_impl_reflection
#error "__cpp_impl_reflection not defined"
#endif

constexpr std::meta::token_sequence t = ^^{ a };
static_assert (t == ^^{ a });
static_assert (^^int == ^^int);
