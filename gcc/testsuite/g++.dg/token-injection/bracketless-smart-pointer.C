// Bracketless fallback through operator-> (user decision 2026-12-04):
// `sp->name!` with no macro `name` looks for the static token_sequence
// member in the class that `->` reaches, applying a class's operator->
// repeatedly as the built-in `->` does (as the friend-macro lookup of an
// `->` receiver does), not in the class of `sp` itself.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
#include <meta>

struct X {
  int v;
  constexpr int get () const { return v; }
  static constexpr std::meta::token_sequence field = ^^{ v };
  static constexpr std::meta::token_sequence getter = ^^{ get () };
};
struct SP {
  X *p;
  constexpr X *operator-> () const { return p; }
  // Not found through `->`: the member of the pointee is meant.
  static constexpr std::meta::token_sequence field = ^^{ no_such_member };
};
struct SP2 {
  SP sp;
  constexpr SP operator-> () const { return sp; }
};

constexpr int
f ()
{
  X x{7};
  SP sp{&x};
  SP2 sp2{{&x}};
  return sp->field! + sp->getter! * 10 + sp2->field! * 100 + sp2->getter! * 1000;
}
static_assert (f () == 7777);

// Dependent receiver: looked up at instantiation.
template <class P> constexpr int g (P p) { return p->field! + p->getter!; }
constexpr int h () { X x{3}; return g (SP{&x}) + g (SP2{{&x}}) + g (&x); }
static_assert (h () == 18);
