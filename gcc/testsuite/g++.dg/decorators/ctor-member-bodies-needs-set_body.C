// (needs std::meta::set_body: add1 replaces the constructor) Decorated constructors: the prototype is parsed in a reserved class named
// like the class, so it is a constructor there.  The bodies and
// mem-initializers of member prototypes are not parsed (they name members
// of the real class).  Combination test round 2.
// { dg-do run }
// { dg-skip-if "needs std::meta::set_body (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
using seq = std::meta::token_sequence;
consteval seq same(std::meta::info p) { return declaration_tokens_of(p); }
consteval seq add1(std::meta::info p) {
  return ^^{ \(std::meta::id(identifier_of(parent_of(p)))) (\(type_of(parameters_of(p)[0])) x) : v(x + 1) {} };
}
struct C2 {
  int v;
  @add1 constexpr C2(int x) : v(x) {}
};
int main() { C2 c(1); if (c.v != 2) __builtin_abort (); }
