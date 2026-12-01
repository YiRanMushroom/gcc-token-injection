// project extension X1 — function_body_of throws for functions without a written body (declared only, = default, = delete, implicit) and for non-functions
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-reflections" }

#include <meta>

int declared_only(int);
int deleted(int) = delete;
int defined_later(int);

struct S {
  int v;
  S() = default;
  S(const S&) = delete;
  bool operator==(const S&) const = default;
  void pure_like();                     // no definition in this TU
};
struct Implicit { int v; };
struct Abstract { virtual void pv() = 0; };

consteval bool throws(std::meta::info r) {
  try { (void)function_body_of(r); return false; }
  catch (const std::meta::exception&) { return true; }
}
consteval bool all_functions_throw(std::meta::info cls) {
  for (auto m : members_of(cls, std::meta::access_context::unchecked()))
    if (is_function(m) && !throws(m)) return false;
  return true;
}

static_assert(throws(^^declared_only));
static_assert(throws(^^deleted));
static_assert(all_functions_throw(^^S));          // defaulted, deleted, undefined
static_assert(all_functions_throw(^^Implicit));   // implicit special members
static_assert(throws(^^Abstract::pv));
static_assert(throws(^^S));
static_assert(throws(^^S::v));
static_assert(throws(^^int));
static_assert(throws(std::meta::info{}));

// Availability follows the point of the query.
static_assert(throws(^^defined_later));
int defined_later(int x) { return x; }
static_assert(!throws(^^defined_later));

// The body of an in-class member function is recorded when it is parsed,
// which is at the end of the class.
struct Late {
  void f() {}
  static constexpr bool inside = throws(^^f);
};
static_assert(Late::inside);
static_assert(!throws(^^Late::f));

constexpr auto t = function_body_of(^^declared_only);   // { dg-error "uncaught exception" }

// A token sequence is not a reflection: a type error, not an exception.
constexpr auto u = function_body_of(^^{ { } });         // { dg-error "" }
