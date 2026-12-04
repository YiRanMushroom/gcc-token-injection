// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection" }
// obj.[:base:] where obj's class is derived from the base-specifier's class
// ([expr.ref]): the B subobject of obj's D subobject.

#include <meta>

struct A { int a = 1; };
struct B : A { int b = 2; };
struct C : B { int c = 3; };
struct E : C {};

constexpr auto ba = std::meta::bases_of (^^B, std::meta::access_context::unchecked ())[0];
constexpr auto cb = std::meta::bases_of (^^C, std::meta::access_context::unchecked ())[0];

constexpr C c;
static_assert (c.[:ba:].a == 1);
static_assert (&c.[:ba:] == static_cast<const A *> (&c));

int
main ()
{
  E e;
  e.[:ba:].a = 5;
  if (e.a != 5)
    __builtin_abort ();
  E *p = &e;
  if (&p->[:cb:] != static_cast<B *> (&e) || p->[:ba:].a != 5)
    __builtin_abort ();
}
