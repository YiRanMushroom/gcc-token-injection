// What modrefl-2_e.C exported with add_module_export: the partition and the
// re-exported module mr2dep (a second-level import), an entity of mr2dep2
// put into namespace reexp, one into its own namespace.  A module reached
// only through an export import is not imported directly.
// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

#include <meta>
import mr2;
using namespace std::meta;

consteval bool indirect_throws() {
  try { (void) reflect_module!(mr2dep); }
  catch (std::meta::exception &e) { return true; }
  return false;
}
static_assert(indirect_throws());
static_assert(is_module(reflect_module!(mr2)));
static_assert(is_module_partition(part_refl));
static_assert(module_name_of(part_refl) == "mr2:part");
static_assert(part_refl != reflect_module!(mr2));

int main() {
  if (dep_fn() != 5) return 1;
  if (part_fn() != 7) return 2;
  if (reexp::dep2() != 9) return 3;
  if (d2::g() != 3) return 4;
  if (use_impl() != 11) return 5;
  return 0;
}
