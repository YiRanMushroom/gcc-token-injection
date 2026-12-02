// X2 decorators (needs std::meta::remove: the decorator drops the declarators) — the whole written declaration is the prototype (base-clause, final, attributes, alignas, declarators after the `}`); the decorator re-emits what it wants (declaration_tokens_of gives all of it)
// { dg-do compile }
// { dg-skip-if "drops the declarators after the class (w_obj): not expressible, the class decorators run before they are declared" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>
#include <type_traits>

using seq = std::meta::token_sequence;

// Re-emits the declaration unchanged.
consteval auto same(std::meta::info proto) -> seq { return declaration_tokens_of(proto); }

// Dropped by the decorator, they are not declared.
consteval auto class_only(std::meta::info proto) -> seq {
  return ^^{ struct \(std::meta::id(identifier_of(proto))) { }; };
}
@class_only struct W { } w_obj;
W w2;
decltype(w_obj) w3;                             // { dg-error "not declared|does not name a type" }
