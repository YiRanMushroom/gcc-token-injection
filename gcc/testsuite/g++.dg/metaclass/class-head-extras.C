// project extension (milestones-r1.md X2) — parts of a class-head the milestone does not mention: base-clause, `final`, attributes, declarators after `}`
// Decided (X2): the head is an ordinary class head apart from the `(metafn)`.
// Base-clause, `final` and attributes belong to Name; the prototype is
// parsed with the same head, so that the written body can use base members
// and the metafunction can ask bases_of(proto).  A declarator after `}`
// declares an object of type Name.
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

struct Base { int b = 1; };

struct(copy_data) D : Base { int d; };
static_assert(std::is_base_of_v<Base, D>);
static_assert(sizeof(D) == 2 * sizeof(int));

// The metafunction sees the bases.
consteval auto count_bases(std::meta::info proto) -> std::meta::token_sequence {
  auto n = bases_of(proto, std::meta::access_context::unchecked()).size();
  return ^^{ static constexpr int bases = \(n); };
}
struct Other {};
struct(count_bases) Two : Base, Other { };
static_assert(Two::bases == 2);

// The written body can use base members; the returned body too.
consteval auto getter(std::meta::info) -> std::meta::token_sequence {
  return ^^{ constexpr int get() const { return b; } };
}
struct(getter) G : Base { int unused = b; };
static_assert(G{}.get() == 1);

struct(copy_data) Fin final { int v; };
static_assert(std::is_final_v<Fin>);

struct(copy_data) [[nodiscard]] Attr { int v; };
struct alignas(16) (copy_data) Al { int v; };   // { dg-error "" }  the `(metafn)` follows the class-key directly
struct(copy_data) alignas(16) Al2 { int v; };
static_assert(alignof(Al2) == 16);

// Declarators after the definition.
struct(copy_data) V { int v; } v_obj, *v_ptr = &v_obj;
static_assert(std::is_same_v<decltype(v_obj), V>);

// The returned tokens cannot add to the head (bases): the tokens are a member-specification.  A metafunction that
// wants a base asks the user to write it.
consteval auto wants_base(std::meta::info) -> std::meta::token_sequence { return ^^{ : Base { } }; } // { dg-error "" }
struct(wants_base) W { };                       // { dg-message "in token sequence injected here" }
