// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// Value-dependent annotations of base-specifiers of class templates,
// including the pack expansion form, are substituted per base.

#include <meta>

using namespace std::meta;

consteval info
base (info c, std::size_t i)
{
  return bases_of (c, access_context::unchecked ())[i];
}

template <class T>
consteval T
value (info b, std::size_t i)
{
  return extract<T> (annotations_of (b)[i]);
}

struct B1 {}; struct P1 { char c; }; struct P4 { int i; };

template <int N, class... Ts> struct T : [[=N]] B1, [[=sizeof (Ts)]] Ts... {};
using TI = T<5, P1, P4>;
static_assert (annotations_of (base (^^TI, 0)).size () == 1);
static_assert (value<int> (base (^^TI, 0), 0) == 5);
static_assert (value<std::size_t> (base (^^TI, 1), 0) == 1);
static_assert (value<std::size_t> (base (^^TI, 2), 0) == sizeof (P4));

template <class U, class... Ts>
struct T2 : [[=U{3}]] B1, [[=1, =sizeof (Ts) * 2]] Ts... {};
using X = T2<int, P1, P4>;
static_assert (value<int> (base (^^X, 0), 0) == 3);
static_assert (annotations_of (base (^^X, 1)).size () == 2);
static_assert (value<int> (base (^^X, 2), 0) == 1);
static_assert (value<std::size_t> (base (^^X, 1), 1) == 2);
static_assert (value<std::size_t> (base (^^X, 2), 1) == 8);
// Each base of the expansion has its own annotations.
static_assert (annotations_of (base (^^X, 1))[0]
	       != annotations_of (base (^^X, 2))[0]);

template <class X> struct U : [[=7]] B1, [[=8]] X {};
static_assert (value<int> (base (^^U<P1>, 0), 0) == 7);
static_assert (value<int> (base (^^U<P4>, 1), 0) == 8);

int nc;
template <int N> struct F : [[=N == 1 ? nc : N]] B1 {};
F<2> f2;
static_assert (value<int> (base (^^F<2>, 0), 0) == 2);
F<1> f1;	// { dg-error "not usable in a constant expression" "" { target *-*-* } .-3 }
