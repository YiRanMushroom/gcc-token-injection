// X2 decorators (needs std::meta::remove: the results drop members or the class) — @m struct Name { }: the written class is a hidden prototype, m(^^prototype) returns tokens, and those tokens are parsed where the class was written; they may declare zero, one or several things
// { dg-do compile }
// { dg-skip-if "needs std::meta::remove (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

using seq = std::meta::token_sequence;

// `struct Name { BODY };` for the prototype's name.
consteval seq as_class(std::meta::info proto, seq body) {
  return ^^{ struct \(std::meta::id(identifier_of(proto))) { \(body) }; };
}

// Writes the prototype's data members out again and adds a member function.
consteval auto with_count(std::meta::info proto) -> seq {
  seq body = ^^{ };
  int n = 0;
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked())) {
    body += ^^{ \(type_of(m)) \(std::meta::id(identifier_of(m))) {}; };
    ++n;
  }
  body += ^^{ static constexpr int member_count() { return \(n); } };
  return as_class(proto, body);
}

// An empty class of the same name.
consteval auto empty(std::meta::info proto) -> seq { return as_class(proto, ^^{ }); }

@with_count struct Pair {
  int first;
  double second;
  void not_copied() {}
};
@empty struct Nothing { int ignored; };

static_assert(std::is_same_v<decltype(Pair::first), int>);
static_assert(std::is_same_v<decltype(Pair::second), double>);
static_assert(Pair::member_count() == 2);
template <class T> concept has_not_copied = requires (T t) { t.not_copied(); };
static_assert(not has_not_copied<Pair>);
static_assert(std::is_empty_v<Nothing>);

// Zero declarations: the name is not declared at all.
consteval auto erase(std::meta::info) -> seq { return ^^{ }; }
@erase struct Gone { };

