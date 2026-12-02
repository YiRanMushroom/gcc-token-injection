// X2 decorators (needs std::meta::remove: constify replaces the data members) — @a @b decl = a(b(decl)): the decorator nearest the declaration runs first; each result but the last is parsed as a new hidden prototype (the entity of the same name) that is passed to the next
// { dg-do compile }
// { dg-skip-if "needs std::meta::remove (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

using seq = std::meta::token_sequence;

consteval seq as_class(std::meta::info proto, seq body) {
  return ^^{ struct \(std::meta::id(identifier_of(proto))) { \(body) }; };
}

consteval seq copy_data(std::meta::info proto) {
  seq body = ^^{ };
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked()))
    body += ^^{ \(type_of(m)) \(std::meta::id(identifier_of(m))) {}; };
  return body;
}

// Adds a member `extra`.
consteval auto add_extra(std::meta::info proto) -> seq {
  return as_class(proto, ^^{ \(copy_data(proto)) int extra {}; });
}
// Makes every data member const.
consteval auto constify(std::meta::info proto) -> seq {
  seq body = ^^{ };
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked()))
    body += ^^{ const \(type_of(m)) \(std::meta::id(identifier_of(m))) {}; };
  return as_class(proto, body);
}
// Records how many data members its input had.
consteval auto count(std::meta::info proto) -> seq {
  auto n = nonstatic_data_members_of(proto, std::meta::access_context::unchecked()).size();
  return as_class(proto, ^^{ \(copy_data(proto)) static constexpr int seen = \(n); });
}

// Order matters: the lower decorator runs first.
@constify @add_extra struct A { int v; };      // extra is added, then everything is made const
@add_extra @constify struct B { int v; };      // v is made const, then a non-const extra is added
static_assert(std::is_same_v<decltype(A::v), const int> and std::is_same_v<decltype(A::extra), const int>);
