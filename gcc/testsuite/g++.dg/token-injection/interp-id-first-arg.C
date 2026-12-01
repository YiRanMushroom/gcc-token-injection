// P3294R2 §4.2 — the first argument of \id must be string-like; \id needs at least one argument
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>
using namespace std::literals;

constexpr auto t1 = ^^{ \id(1, "x"sv) };     // { dg-error "" }
constexpr auto t2 = ^^{ \id(1) };            // { dg-error "" }
constexpr auto t3 = ^^{ \id() };             // { dg-error "" }
constexpr auto t4 = ^^{ \id("x"sv, 1.5) };   // { dg-error "" }
constexpr auto t5 = ^^{ \id("x"sv, ^^int) }; // { dg-error "" }
