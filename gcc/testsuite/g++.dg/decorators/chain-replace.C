// @a @b decl: the decorator nearest the declaration runs first.  constify
// replaces the class (std::meta::replace) with one whose data members are
// const; a decorator that has not run yet runs on the new class, what the
// earlier ones did is in the class constify sees.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

using namespace std::meta;

// Adds a member `extra`.
consteval decorator_result add_extra(info) {
  return add_members(^^{ int extra {}; });
}
// The class again, with every data member const.
consteval decorator_result constify(info cls) {
  token_sequence ts;
  for (info m : nonstatic_data_members_of(cls, access_context::unchecked()))
    ts += ^^{ const \(type_of(m)) \id(identifier_of(m)) {}; };
  return replace(^^{ struct \id(identifier_of(cls)) { \tokens(ts) }; });
}
// Records how many data members it saw.
consteval decorator_result count(info cls) {
  auto n = nonstatic_data_members_of(cls, access_context::unchecked()).size();
  return add_members(^^{ static constexpr int seen = \(n); });
}

// Order matters: the lower decorator runs first.
@constify @add_extra struct A { int v; };      // extra is added, then everything is made const
@add_extra @constify struct B { int v; };      // v is made const, then a non-const extra is added
@count @add_extra struct D { int v; };
@count @constify @add_extra struct E { int v; };
static_assert(std::is_same_v<decltype(A::v), const int> and std::is_same_v<decltype(A::extra), const int>);
static_assert(std::is_same_v<decltype(B::v), const int> and std::is_same_v<decltype(B::extra), int>);
static_assert(D::seen == 2);
static_assert(E::seen == 2 and std::is_same_v<decltype(E::extra), const int>);
