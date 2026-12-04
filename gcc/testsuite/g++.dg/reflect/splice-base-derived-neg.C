// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }

#include <meta>

struct A { int a; };
struct B : A {};
struct X : B {};
struct Y : B {};
struct Z : X, Y {};
struct U {};

constexpr auto ba = std::meta::bases_of (^^B, std::meta::access_context::unchecked ())[0];

void
f (Z z, U u, A a)
{
  (void) z.[:ba:];	// { dg-error "ambiguous base" }
  (void) u.[:ba:];	// { dg-error "is not a base type" }
  (void) a.[:ba:];	// { dg-error "is not a base type" }
}
