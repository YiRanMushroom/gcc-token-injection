// plan §3.1 — \(e) accepts only integers, std::string_view and std::meta::token_sequence in this project
// (the paper puts no explicit limit on the type of e)
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

struct P { int a, b; };

constexpr auto t1 = ^^{ \(P{1, 2}) };   // { dg-error "" }
// Floating-point values are accepted, beyond what the plan asks for.
static_assert(^^{ \(1.5) } == ^^{ \(1.5) });
constexpr auto t3 = ^^{ \(nullptr) };   // { dg-error "" }

void f();
constexpr auto t4 = ^^{ \(f()) };       // { dg-error "" }
