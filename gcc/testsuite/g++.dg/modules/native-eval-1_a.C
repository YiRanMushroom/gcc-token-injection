// Native consteval functions (<gtl/native_eval>): this file is the native
// library (libtinnev1.so), built by this compiler with the native-side
// decorators; _b calls it at compile time and checks the mismatch errors.
// { dg-do link { target c++26 } }
// { dg-additional-options "-shared -fPIC -freflection -ftoken-injection -fmetaclass -ftoken-reflections" }
// { dg-final { file rename -force native-eval-1_a.exe libtinnev1.so } }

#define TOKEN_INJECTION_RUNTIME
#include <gtl/native_eval>

namespace geo
{
  @wire_implementation struct point { double x, y; };

  // Two overloads of one qualified name: one entry, dispatched by
  // signature.
  @native_consteval_implementation double
  norm2 (const point &p)
  { return p.x * p.x + p.y * p.y; }
  @native_consteval_implementation double
  norm2 (double a)
  { return a * a; }

  @native_consteval_implementation point
  mirror (const point &p)
  { return { p.y, p.x }; }

  namespace impl
  {
    @native_consteval_implementation int
    twice (int x)
    { return 2 * x; }
  }
}
