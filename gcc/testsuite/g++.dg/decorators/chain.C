// X2 decorators — @a @b decl = a(b(decl)): the decorator nearest the declaration runs first; each result but the last is parsed as a new hidden prototype (the entity of the same name) that is passed to the next
// { dg-do compile }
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
  return as_class(proto, ^^{ \(copy_data(proto)) int extra {}; });  // { dg-error "redeclaration" }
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
static_assert(std::is_same_v<decltype(B::v), const int> and std::is_same_v<decltype(B::extra), int>);

// Each stage sees the previous stage's output as a class.
@add_extra @count struct C { int a; int b; };
@count @add_extra struct D { int a; int b; };
@add_extra @add_extra struct E { int a; };     // { dg-message "in token sequence injected here" }  second stage declares `extra` twice
// `seen` is a static member: copy_data in add_extra drops it from C.
template <class T> concept has_seen = requires { T::seen; };
static_assert(not has_seen<C>);
static_assert(D::seen == 3);

// Three stages; the same function twice.
@count @constify @count struct F { int a; };
static_assert(F::seen == 1 and std::is_same_v<decltype(F::a), const int>);

// The intermediate prototypes are hidden like the first one, and each is a
// type of its own (proto-is-separate.C): the final class is named by name.
consteval auto self_ptr(std::meta::info proto) -> seq {
  return as_class(proto, ^^{ \(copy_data(proto)) \(std::meta::id(identifier_of(proto)))* self {}; });
}
@add_extra @self_ptr struct G { int a; };
// self_ptr wrote `G* self` into the second prototype, where `G` is that
// prototype; add_extra copies the member by type reflection, so the final
// member is a pointer to the second prototype, not to G.
static_assert(not std::is_same_v<decltype(G::self), G*>);
// identifier_of an intermediate prototype is `Name`, like the first one.
consteval auto name_is_h(std::meta::info proto) -> seq {
  if (identifier_of(proto) != "H") throw "unexpected name";
  return as_class(proto, copy_data(proto));
}
@name_is_h @name_is_h struct H { int a; };

// A failing stage stops the chain; the error is reported at the
// decorators, and the class stays as written.
consteval auto refuse(std::meta::info) -> seq { throw "refused"; }
@constify @refuse @add_extra struct I { int a; };       // { dg-error "uncaught exception" }
static_assert(std::is_same_v<decltype(I::a), int>);

// Each stage's output is parsed before the next stage runs.
consteval auto broken(std::meta::info) -> seq { return ^^{ int ; ; = }; } // { dg-error "" }
consteval auto ignore(std::meta::info) -> seq { return ^^{ }; }
@ignore @broken struct J { };                           // { dg-message "in token sequence injected here" }
// { dg-error "does not declare 'J'" "" { target *-*-* } .-1 }

// An intermediate result must declare the prototype's name.
consteval auto rename(std::meta::info) -> seq { return ^^{ struct Other { }; }; }
@ignore @rename struct K { };                           // { dg-error "does not declare 'K'" }
