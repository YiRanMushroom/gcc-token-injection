// Wire types that cannot be changed (gtl::wire<T>): this file is the native
// library (libtinnev2.so); _b calls it at compile time.  The types are in
// native-eval-2.h, shared by both sides.
// { dg-do link { target c++26 } }
// { dg-additional-options "-shared -fPIC -freflection -ftoken-injection -fmetaclass -ftoken-reflections -fproc-macro" }
// { dg-final { file rename -force native-eval-2_a.exe libtinnev2.so } }

#define TOKEN_INJECTION_RUNTIME
#include "native-eval-2.h"

namespace geo
{
  @native_consteval_implementation int
  area (const third::rect &r)
  { return r.w * r.h; }

  @native_consteval_implementation third::rect
  grow (const third::rect &r, int d)
  { return third::rect { r.w + d, r.h + d }; }

  @native_consteval_implementation third::temp
  warmer (const third::temp &t)
  { return third::temp (t.kelvin () + 1); }

  @native_consteval_implementation std::pair<int, double>
  swap_pair (const std::pair<double, int> &p)
  { return std::pair<int, double> (p.second, p.first); }

  @native_consteval_implementation std::optional<int>
  half (int x)
  {
    if (x % 2)
      return std::nullopt;
    return x / 2;
  }

  @native_consteval_implementation int
  or_zero (const std::optional<int> &o)
  { return o.value_or (0); }
}
