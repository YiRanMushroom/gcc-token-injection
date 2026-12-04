// Wire types that cannot be changed: calls into libtinnev2.so (_a) with a
// type wired by gtl::implement_wire<T>!(), one with a hand-written
// gtl::wire<T>, and std::pair / std::optional both ways.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fmetaclass -ftoken-reflections -fproc-macro -fnative-macro-lib=./libtinnev2.so" }
// { dg-final { file delete libtinnev2.so } }

#include "native-eval-2.h"

namespace geo
{
  @native_consteval consteval int area (const third::rect &);
  @native_consteval consteval third::rect grow (const third::rect &, int);
  @native_consteval consteval third::temp warmer (const third::temp &);
  @native_consteval consteval std::pair<int, double>
  swap_pair (const std::pair<double, int> &);
  @native_consteval consteval std::optional<int> half (int);
  @native_consteval consteval int or_zero (const std::optional<int> &);
}

static_assert (geo::area (third::rect { 3, 4 }) == 12);
static_assert (geo::grow (third::rect { 1, 2 }, 1).h == 3);
static_assert (geo::warmer (third::temp (300)).kelvin () == 301);
static_assert (geo::swap_pair (std::pair<double, int> (1.5, 2))
               == std::pair<int, double> (2, 1.5));
static_assert (geo::half (4) == 2);
static_assert (!geo::half (3).has_value ());
static_assert (geo::or_zero (std::optional<int> (7)) == 7);
static_assert (geo::or_zero (std::nullopt) == 0);

// The check values are those of the qualified names and element types, as
// @wire computes them.
static_assert (gtl::native::wire::access<third::rect>::check ()
               == gtl::native::wire::check<std::tuple<int, int>> ("third::rect"));
