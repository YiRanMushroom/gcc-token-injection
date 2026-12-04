// Native consteval function templates: this file is the native library
// (libtinnev3.so).  The template has @native_consteval_implementation and
// the library provides the specializations it explicitly instantiates;
// _b calls them and checks the error for one it does not provide.
// { dg-do link { target c++26 } }
// { dg-additional-options "-shared -fPIC -freflection -ftoken-injection -fmetaclass -ftoken-reflections" }
// { dg-final { file rename -force native-eval-3_a.exe libtinnev3.so } }

#define TOKEN_INJECTION_RUNTIME
#include "native-eval-3.h"

namespace geo
{
  @native_consteval_implementation template <class T>
  T norm2 (const vec<T> &v)
  { return v.x * v.x + v.y * v.y; }

  template double norm2<double> (const vec<double> &);
  template int norm2<int> (const vec<int> &);

  // A non-type template argument, which no parameter shows.
  @native_consteval_implementation template <int N>
  int scaled (int x)
  { return N * x; }

  template int scaled<3> (int);
}
