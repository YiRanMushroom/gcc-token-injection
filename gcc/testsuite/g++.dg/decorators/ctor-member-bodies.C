// Decorated constructors: the prototype is parsed in a reserved class named
// like the class, so it is a constructor there.  The bodies and
// mem-initializers of member prototypes are not parsed (they name members
// of the real class).  Combination test round 2.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
using seq = std::meta::token_sequence;
consteval seq same(std::meta::info p) { return declaration_tokens_of(p); }
consteval seq add1(std::meta::info p) {
  return ^^{ \(std::meta::id(identifier_of(parent_of(p)))) (\(type_of(parameters_of(p)[0])) x) : v(x + 1) {} };
}
struct WithCtor {
  int v;
  @same WithCtor(int x) : v(x) {}
  @same explicit WithCtor(long x, int) : v(x * 2) {}
};
struct C2 {
  int v;
  @add1 constexpr C2(int x) : v(x) {}
};
struct M {
  int v = 4;
  @same int get() const { return v + w(); }
  int w() const { return 1; }
};
int main(){
  WithCtor w(3); WithCtor w2(5L, 0);
  C2 c(1);
  M m;
  if (w.v != 3 || w2.v != 10 || c.v != 2 || m.get() != 5)
    __builtin_abort ();
}
