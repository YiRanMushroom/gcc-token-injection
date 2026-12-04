// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// A reflection of an annotation stored in a constexpr variable compares
// equal to the same annotation obtained again; distinct annotations,
// including those of different instantiations, compare unequal.

#include <meta>

using namespace std::meta;

struct Tag { int v; };
struct [[=1, =Tag{2}, =1]] S {};

constexpr info a0 = annotations_of (^^S)[0];
constexpr info a1 = annotations_of (^^S)[1];
static_assert (a0 == annotations_of (^^S)[0]);
static_assert (a1 == annotations_of (^^S)[1]);
static_assert (a0 != a1);
static_assert (a0 != annotations_of (^^S)[2]);
constexpr bool same = (a0 == annotations_of (^^S)[0]);
static_assert (same);
static_assert (extract<int> (a0) == 1);
static_assert (type_of (a1) == ^^const Tag);

template <int N> struct [[=N, =2]] T {};
constexpr info t1 = annotations_of (^^T<1>)[0];
static_assert (t1 == annotations_of (^^T<1>)[0]);
static_assert (t1 != annotations_of (^^T<2>)[0]);
static_assert (annotations_of (^^T<1>)[1] != annotations_of (^^T<2>)[1]);
static_assert (annotations_of (^^T<1>)[1] == annotations_of (^^T<1>)[1]);

template <int... N> struct [[=N...]] P {};
static_assert (annotations_of (^^P<1, 1>)[0] != annotations_of (^^P<1, 1>)[1]);
constexpr info p1 = annotations_of (^^P<1, 1>)[1];
static_assert (p1 == annotations_of (^^P<1, 1>)[1]);
