// P3294R2 §4.2 — \id must produce something that is a valid identifier
// (the paper never says what happens otherwise; this project diagnoses it when
// the token sequence expression is evaluated)
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>
using namespace std::literals;

constexpr auto t1 = ^^{ \id(""sv) };        // { dg-error "" }
constexpr auto t2 = ^^{ \id("a b"sv) };     // { dg-error "" }
constexpr auto t3 = ^^{ \id("1x"sv) };      // { dg-error "" }
constexpr auto t4 = ^^{ \id("a+b"sv) };     // { dg-error "" }
constexpr auto t5 = ^^{ \id("x"sv, -1) };   // { dg-error "" }

// Not tested here (see INDEX.md, ambiguities): \id("int"sv), \id("__x"sv).
