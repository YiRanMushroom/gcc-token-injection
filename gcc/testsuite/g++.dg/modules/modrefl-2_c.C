// Module reflections in an interface partition.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

module;
#include <meta>
export module mr2:part;
// { dg-module-cmi mr2:part }
using namespace std::meta;
static_assert(module_name_of(current_module()) == "mr2:part");
static_assert(is_module_partition(current_module()));
static_assert(is_module_interface_unit() && is_module_partition_unit() && !is_module_implementation_unit());
static_assert(reflect_module!(:part) == current_module());
static_assert(reflect_module!(mr2:part) == current_module());
static_assert(reflect_module!(mr2) != current_module());
export int part_fn() { return 7; }
