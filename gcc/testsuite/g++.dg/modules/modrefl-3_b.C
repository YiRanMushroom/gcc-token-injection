// The entities exported by decorators in modrefl-3_a.C; the same decorator
// is a no-op outside a module interface unit.
// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

#include <meta>
import mr3;
using namespace std::meta;

@export_entity int here() { return 0; }

int main() {
  if (dfn() != 1 || dvar != 2 || DS{}.v != 3 || DT<int>{6}.v != 6)
    return 1;
  Al al = 0;
  if (tw(2) != 4 || vt<int> != 1 || al != 0)
    return 3;
  namespace a = dns;
  namespace b = dns2::inner;
  namespace c = reopened;
  if (from_class() != 4 || from_fn() != 5)
    return 2;
  return here();
}
