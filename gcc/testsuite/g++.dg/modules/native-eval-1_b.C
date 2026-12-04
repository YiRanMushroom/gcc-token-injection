// Native consteval functions: calls into libtinnev1.so (_a), and the three
// mismatch errors: a wire type of another qualified name (the signature
// check value includes the qualified names of wire types, so it is a
// signature the library does not have), a signature the library does not
// have (the error lists the ones it has), and a missing implementation (the
// error names the library and the qualified name).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fmetaclass -ftoken-reflections -fnative-macro-lib=./libtinnev1.so" }
// { dg-final { file delete libtinnev1.so } }

#include <gtl/native_eval>

namespace geo
{
  @wire struct point { double x, y; };
  @native_consteval consteval double norm2 (const point &);
  @native_consteval consteval double norm2 (double);
  @native_consteval consteval point mirror (const point &);
  @native_consteval (geo::impl::twice) consteval int doubled (int);
}

static_assert (geo::norm2 (geo::point { 3, 4 }) == 25.0);
static_assert (geo::norm2 (3.0) == 9.0);
static_assert (geo::mirror (geo::point { 1, 2 }).x == 2.0);
static_assert (geo::doubled (21) == 42);

// The same members in another namespace: another entity.
namespace other
{
  @wire struct point { double x, y; };
  @native_consteval (geo::mirror) consteval point mirror (const point &);
}
constexpr double m = other::mirror (other::point { 1, 2 }).x; // { dg-error "geo::mirror: the native library has no implementation with the signature other::point geo::mirror\\(other::point\\); it has geo::point geo::mirror\\(geo::point\\)" }

// A signature the library does not have.
namespace geo
{
  @native_consteval consteval double norm2 (int);
}
constexpr double n = geo::norm2 (3); // { dg-error "geo::norm2: the native library has no implementation with the signature double geo::norm2\\(int\\); it has double geo::norm2\\(geo::point\\), double geo::norm2\\(double\\)" }

// No implementation at all.
namespace geo
{
  @native_consteval consteval double volume (const point &);
}
constexpr double v = geo::volume (geo::point { 1, 1 }); // { dg-error "geo::volume: no native implementation: its entry gtl_consteval__geo__volume is not defined in the libraries given with -fnative-macro-lib= \\(./libtinnev1.so\\); define it with @native_consteval_implementation or TIN_CONSTEVAL" }
// { dg-prune-output "non-constant condition|in 'constexpr' expansion" }
