// X2 decorators — the whole written declaration is the prototype (base-clause, final, attributes, alignas, declarators after the `}`); the decorator re-emits what it wants (declaration_tokens_of gives all of it)
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>
#include <type_traits>

using seq = std::meta::token_sequence;

// Re-emits the declaration unchanged.
consteval auto same(std::meta::info proto) -> seq { return declaration_tokens_of(proto); }

struct Base { int b = 1; };

@same struct D : Base { int d; };
static_assert(std::is_base_of_v<Base, D>);
static_assert(sizeof(D) == 2 * sizeof(int));

// The prototype has the bases; the decorator sees them.
consteval auto count_bases(std::meta::info proto) -> seq {
  auto n = bases_of(proto, std::meta::access_context::unchecked()).size();
  return ^^{
    struct \(std::meta::id(identifier_of(proto))) : \(base_clause_tokens_of(class_definition_of(proto))) {
      static constexpr int bases = \(n);
    };
  };
}
struct Other {};
@count_bases struct Two : Base, Other { };
static_assert(Two::bases == 2 and std::is_base_of_v<Other, Two>);

// The written body can use base members.
@same struct G : Base { int copy = b; };
static_assert(G{}.copy == 1);

@same struct Fin final { int v; };
static_assert(std::is_final_v<Fin>);
@same struct alignas(16) Al { int v; };
static_assert(alignof(Al) == 16);
@same struct [[nodiscard]] Attr { int v; };

// Declarators after the `}` are part of the declaration: re-emitted, they
// declare objects of the real class.
@same struct V { int v; } v_obj, *v_ptr = &v_obj;
static_assert(std::is_same_v<decltype(v_obj), V>);

// Dropped by the decorator, they are not declared.
consteval auto class_only(std::meta::info proto) -> seq {
  return ^^{ struct \(std::meta::id(identifier_of(proto))) { }; };
}
@class_only struct W { } w_obj;
W w2;
decltype(w_obj) w3;                             // { dg-error "not declared|does not name a type" }
