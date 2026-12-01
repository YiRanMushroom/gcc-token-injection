// project extension X1 — -ftoken-reflections implies -ftoken-injection and -freflection
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-reflections" }

#include <meta>

#ifndef __cpp_impl_token_reflections
#error "no __cpp_impl_token_reflections"
#endif
#ifndef __cpp_impl_token_injection
#error "no __cpp_impl_token_injection"
#endif
#ifndef __cpp_impl_reflection
#error "no __cpp_impl_reflection"
#endif

int f() { return 1; }
static_assert(body_tokens_of(function_body_of(^^f)) == ^^{ { return 1; } });
