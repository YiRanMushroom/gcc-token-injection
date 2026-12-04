// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// An annotation pack expansion [[=N...]] on a base-specifier: each element
// becomes one annotation of the base at instantiation.

#include <meta>

using namespace std::meta;

consteval info
base (info c, std::size_t i)
{
  return bases_of (c, access_context::unchecked ())[i];
}

struct B {}; struct P1 {}; struct P2 {};

template <int... N> struct D : [[=N...]] B {};
D<1, 2> d;
static_assert (annotations_of (base (^^D<1, 2>, 0)).size () == 2);
static_assert (extract<int> (annotations_of (base (^^D<1, 2>, 0))[0]) == 1);
static_assert (extract<int> (annotations_of (base (^^D<1, 2>, 0))[1]) == 2);

D<> e;
static_assert (annotations_of (base (^^D<>, 0)).size () == 0);

// Alongside a plain annotation, and on each base of a base pack expansion.
template <int... N> struct E : [[=0, =N...]] B {};
static_assert (annotations_of (base (^^E<7, 8, 9>, 0)).size () == 4);
static_assert (extract<int> (annotations_of (base (^^E<7, 8, 9>, 0))[3]) == 9);

template <class... Ts> struct F : [[=sizeof (Ts)...]] Ts... {};
static_assert (annotations_of (base (^^F<P1, P2>, 0)).size () == 2);
static_assert (annotations_of (base (^^F<P1, P2>, 1)).size () == 2);
