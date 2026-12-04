// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// A block-scope namespace alias to a dependent splice is an alias in each
// instantiation; reflecting it gives the alias, not the namespace.

#include <meta>

namespace myns { constexpr int x = 2; }
namespace other { constexpr int x = 3; }

template <std::meta::info R>
consteval std::meta::info
f ()
{
  namespace A = [:R:];
  return ^^A;
}
static_assert (f<^^myns> () != ^^myns);
static_assert (std::meta::is_namespace_alias (f<^^myns> ()));
static_assert (std::meta::dealias (f<^^myns> ()) == ^^myns);
static_assert (std::meta::dealias (f<^^other> ()) == ^^other);
static_assert (std::meta::identifier_of (f<^^myns> ()) == "A");

template <std::meta::info R>
int
g ()
{
  namespace A = [:R:];
  namespace B = A;
  return A::x + B::x;
}
int i = g<^^myns> () + g<^^other> ();
