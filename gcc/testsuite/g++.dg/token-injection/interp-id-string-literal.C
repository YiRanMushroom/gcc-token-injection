// P3294R2 4.6 -- which arguments of \id count as strings.
// The plan only asks for std::string_view; this implementation takes a
// string literal or any class object with size () and data (), like the
// message of a static_assert.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string>
#include <string_view>

static_assert(^^{ \id(std::string_view("hello"), 1) } == ^^{ hello1 });
static_assert(^^{ \id("hello", 1) } == ^^{ hello1 });
static_assert(^^{ \id("he", "llo", 1, "x") } == ^^{ hello1x });

consteval std::meta::info f() {
  std::string s = "hello";
  return ^^{ \id(s, s.size()) };
}
static_assert(f() == ^^{ hello5 });

constexpr const char* p = "hello";
constexpr auto t2 = ^^{ \id(p) };                   // { dg-error "must be a string" }
constexpr auto t3 = ^^{ \id(L"hello") };            // { dg-error "ordinary and UTF-8" }
constexpr auto t4 = ^^{ \id("a", p) };              // { dg-error "must be a string or an integer" }
