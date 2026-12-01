// project extension X1 — the token-reflection functions exist only with -ftoken-reflections
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-injection" }

#include <meta>

#ifdef __cpp_impl_token_reflections
#error "macro defined without the flag"
#endif

int f(int a = 1) { return a; }
struct S { int m = 1; S() : m(2) {} };

constexpr auto t1 = function_body_of(^^f);                              // { dg-error "" }
constexpr auto t2 = default_argument_of(parameters_of(^^f)[0]);         // { dg-error "" }
constexpr auto t3 = default_initializer_of(^^S::m);                     // { dg-error "" }
constexpr auto t4 = std::meta::member_initializers_of(^^S);             // { dg-error "" }
constexpr auto t5 = std::meta::body_tokens_of(^^f);                     // { dg-error "" }
constexpr auto t6 = std::meta::is_function_body(^^f);                   // { dg-error "" }
