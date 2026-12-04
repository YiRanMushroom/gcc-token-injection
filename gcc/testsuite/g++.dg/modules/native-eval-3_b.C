// Native consteval function templates: each specialization calls the
// native specialization with its template arguments (libtinnev3.so, _a).
// A specialization the library does not instantiate is an error that lists
// the ones it has.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fmetaclass -ftoken-reflections -fnative-macro-lib=./libtinnev3.so" }
// { dg-final { file delete libtinnev3.so } }

#include "native-eval-3.h"

namespace geo
{
  @native_consteval template <class T>
  consteval T norm2 (const vec<T> &v);

  @native_consteval template <int N>
  consteval int scaled (int x);
}

static_assert (geo::norm2 (geo::vec<double> { 3, 4 }) == 25.0);
static_assert (geo::norm2 (geo::vec<int> { 1, 2 }) == 5);
static_assert (geo::scaled<3> (14) == 42);

constexpr float f = geo::norm2 (geo::vec<float> { 1, 2 }); // { dg-error "geo::norm2: the native library has no implementation with the signature float geo::norm2<float>.geo::vec.; it has double geo::norm2<double>.geo::vec., int geo::norm2<int>.geo::vec." }
constexpr int s = geo::scaled<4> (1); // { dg-error "it has int geo::scaled<3>.int." }
// { dg-prune-output "in 'constexpr' expansion" }
