// Module reflections in an implementation partition; add_module_export throws there.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

module;
#include <meta>
module mr2:impl;
// { dg-module-cmi mr2:impl }
using namespace std::meta;
static_assert(module_name_of(current_module()) == "mr2:impl");
static_assert(!is_module_interface_unit() && is_module_partition_unit() && is_module_implementation_unit());
int impl_fn() { return 11; }
consteval {
  try { add_module_export(^^impl_fn); throw 0; } catch (std::meta::exception &) {}
}
