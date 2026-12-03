// A partition of another module cannot be re-exported.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

module;
#include <meta>
export module mr2user;
// { dg-module-cmi mr2user }
import mr2;
using namespace std::meta;
consteval {
  try { add_module_export(part_refl); throw 0; } catch (std::meta::exception &e) {}
}
