// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -fmetaclass" }

// The importer includes <meta>: the metafunctions of the module use
// std::meta functions that return std::vector, which the reflection
// library looks up by name (KNOWN_ISSUES 543).
#include <meta>
import mt11;
template <class U> concept has_h = requires (U u) { u.h (); };
int main () {
  // Replaced in the importer; the tokens use an exported name, a name with
  // module linkage and the interpolated reflection of it.
  Box<int> b;
  if (b.get () != 52)
    return 1;
  static_assert (sizeof (Box<int>) == sizeof (long));
  if (Box<short>{}.get () != 1)
    return 2;
  static_assert (__is_same (decltype (S<int>::x), long long));
  static_assert (__is_same (decltype (S<short>::x), short));
  if (S<short>{}.h () != 7)
    return 3;
  static_assert (has_h<S<int>> && !has_h<S<char>>);
  return 0;
}
