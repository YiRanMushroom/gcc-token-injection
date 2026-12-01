// project extension (milestones-r1.md X2) — class(a, b) Name { }: metafunctions chain left to right; the output of one is parsed as a new hidden prototype class that is passed to the next
// PROJECT DESIGN (X2 细则, owner decision).
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

consteval auto copy_data(std::meta::info proto) -> std::meta::token_sequence {
  std::meta::token_sequence body = ^^{ };
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked()))
    body += ^^{ \(type_of(m)) \(std::meta::id(identifier_of(m))) {}; };
  return body;
}

// Adds a member `extra`.
consteval auto add_extra(std::meta::info proto) -> std::meta::token_sequence {
  return ^^{ \(copy_data(proto)) int extra {}; };  // { dg-error "redeclaration" }
}
// Makes every data member const.
consteval auto constify(std::meta::info proto) -> std::meta::token_sequence {
  std::meta::token_sequence body = ^^{ };
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked()))
    body += ^^{ const \(type_of(m)) \(std::meta::id(identifier_of(m))) {}; };
  return body;
}
// Records how many data members its input had.
consteval auto count(std::meta::info proto) -> std::meta::token_sequence {
  auto n = nonstatic_data_members_of(proto, std::meta::access_context::unchecked()).size();
  return ^^{ \(copy_data(proto)) static constexpr int seen = \(n); };
}

// Order matters.
struct(add_extra, constify) A { int v; };      // extra is added, then everything is made const
struct(constify, add_extra) B { int v; };      // v is made const, then a non-const extra is added
static_assert(std::is_same_v<decltype(A::v), const int> and std::is_same_v<decltype(A::extra), const int>);
static_assert(std::is_same_v<decltype(B::v), const int> and std::is_same_v<decltype(B::extra), int>);

// Each stage sees the previous stage's output as a class.
struct(count, add_extra) C { int a; int b; };
struct(add_extra, count) D { int a; int b; };
struct(add_extra, add_extra) E { int a; };     // { dg-message "in token sequence injected here" }  second stage declares `extra` twice
// `seen` is a static member: copy_data in add_extra drops it from C.
template <class T> concept has_seen = requires { T::seen; };
static_assert(not has_seen<C>);
static_assert(D::seen == 3);

// Three stages; the same function twice.
struct(count, constify, count) F { int a; };
static_assert(F::seen == 1 and std::is_same_v<decltype(F::a), const int>);

// The intermediate prototypes are hidden like the first one, and each is a
// type of its own (proto-is-separate.C): the final class is named by name.
consteval auto self_ptr(std::meta::info proto) -> std::meta::token_sequence {
  return ^^{ \(copy_data(proto)) \(std::meta::id(identifier_of(proto)))* self {}; };
}
struct(self_ptr, add_extra) G { int a; };
// self_ptr wrote `G* self` into the second prototype, where `G` is that
// prototype; add_extra copies the member by type reflection, so the final
// member is a pointer to the second prototype, not to G.
static_assert(not std::is_same_v<decltype(G::self), G*>);
// identifier_of an intermediate prototype is `Name`, like the first one.
consteval auto name_is_h(std::meta::info proto) -> std::meta::token_sequence {
  if (identifier_of(proto) != "H") throw "unexpected name";
  return copy_data(proto);
}
struct(name_is_h, name_is_h) H { int a; };

// A failing stage stops the chain; the error is reported at the class.
consteval auto refuse(std::meta::info) -> std::meta::token_sequence { throw "refused"; }
struct(add_extra, refuse, constify) I { int a; };       // { dg-error "uncaught exception" }

// Each stage's output must be a valid class body on its own, since it is
// parsed into a class before the next stage runs.
consteval auto broken(std::meta::info) -> std::meta::token_sequence { return ^^{ int ; ; = }; } // { dg-error "" }
consteval auto ignore(std::meta::info) -> std::meta::token_sequence { return ^^{ }; }
struct(broken, ignore) J { };                           // { dg-message "in token sequence injected here" }

// An empty list `class() Name` and a trailing comma `class(a,) Name` are
// errors.
struct() K { };                                         // { dg-error "" }
struct(add_extra,) L { };                               // { dg-error "" }
