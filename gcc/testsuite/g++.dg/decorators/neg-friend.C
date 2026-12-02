// Decorators on friend declarations are not implemented: a clear error, and
// the declaration is parsed without them (combination test round 2).
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using seq = std::meta::token_sequence;
consteval seq same(std::meta::info p) { return declaration_tokens_of(p); }

struct HF {
  int v;
  @same friend constexpr int twice(HF h) { return 2 * h.v; } // { dg-error "decorators on friend declarations are not implemented yet" }
};
static_assert(twice(HF{2}) == 4);
