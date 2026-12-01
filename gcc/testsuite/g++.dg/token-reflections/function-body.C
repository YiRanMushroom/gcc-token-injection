// project extension X1 — function_body_of(f): the tokens between the outer braces of the function body
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-reflections" }

#include <meta>
#include <string_view>
#include <type_traits>
#include <vector>

#define TWICE(x) ((x) * 2)

int add_one(int x) { return x + 1; }
void empty() {}
int with_macro(int x) { return TWICE(x); /* comment */ }
constexpr int nested(int x) { if (x) { return 1; } return 0; }
consteval int immediate() { return 7; }
auto trailing(int x) noexcept -> int { return x; }
int declared_first(int);
int declared_first(int y) { return y; }
// Tokens the parser rewrites in place: template-ids, nested-name-specifiers, decltype.
int rewritten(int z) { std::vector<int> v; decltype(z) w = std::vector<int>::size_type(); return w + v.size(); }

static_assert(function_body_of(^^add_one) == ^^{ return x + 1; });
static_assert(function_body_of(^^add_one) != ^^{ { return x + 1; } });   // braces not included
static_assert(function_body_of(^^empty) == ^^{ });
static_assert(function_body_of(^^empty).empty());
static_assert(std::is_same_v<decltype(function_body_of(^^empty)), std::meta::token_sequence>);
static_assert(function_body_of(^^with_macro) == ^^{ return ((x) * 2); });
static_assert(function_body_of(^^nested) == ^^{ if (x) { return 1; } return 0; });
static_assert(function_body_of(^^immediate) == ^^{ return 7; });
static_assert(function_body_of(^^trailing) == ^^{ return x; });
static_assert(function_body_of(^^declared_first) == ^^{ return y; });
static_assert(function_body_of(^^rewritten)
	      == ^^{ std::vector<int> v; decltype(z) w = std::vector<int>::size_type(); return w + v.size(); });
static_assert(std::string_view(stringize(function_body_of(^^add_one))) == "return x + 1;");

struct S {
  int v;
  int get() const { return v + later; }            // body parsed late; tokens still recorded
  static int stat() { return 1; }
  int out_of_class(int);
  S(int a) : v(a) { v += 1; }           // body only, not the mem-initializer-list
  ~S() { v = 0; }
  operator int() const { return v; }
  S& operator+=(int d) { v += d; return *this; }
  static constexpr int later = 1;
};
int S::out_of_class(int k) { return v * k; }

enum class Kind { ctor, dtor, conversion };
consteval std::meta::info find(std::meta::info cls, Kind k) {
  for (auto m : members_of(cls, std::meta::access_context::unchecked())) {
    if (k == Kind::ctor && is_constructor(m) && is_user_provided(m)) return m;
    if (k == Kind::dtor && is_destructor(m)) return m;
    if (k == Kind::conversion && is_conversion_function(m)) return m;
  }
  throw "not found";
}

static_assert(function_body_of(^^S::get) == ^^{ return v + later; });
static_assert(function_body_of(^^S::stat) == ^^{ return 1; });
static_assert(function_body_of(^^S::out_of_class) == ^^{ return v * k; });
static_assert(function_body_of(^^S::operator+=) == ^^{ v += d; return *this; });
static_assert(function_body_of(find(^^S, Kind::ctor)) == ^^{ v += 1; });
static_assert(function_body_of(find(^^S, Kind::dtor)) == ^^{ v = 0; });
static_assert(function_body_of(find(^^S, Kind::conversion)) == ^^{ return v; });

// Wrapping a body: { \(body) } is again a function body.
static_assert(^^{ int g(int x) { log(); \(function_body_of(^^add_one)) } }
	      == ^^{ int g(int x) { log(); return x + 1; } });

consteval { __report_tokens (function_body_of (^^S::operator+=)); }  // { dg-message "token sequence: v \\+= d; return \\*this;" }
