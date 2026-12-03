// Module reflections in a translation unit that is not a module unit:
// add_module_export throws, the decorator idiom is a no-op, reflect_module
// of a module that is not imported throws naming it.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

#include <meta>
using namespace std::meta;

static_assert(current_module() == info{});
static_assert(!is_module_interface_unit() && !is_module_implementation_unit()
	      && !is_module_partition_unit());

consteval decorator_result export_entity(info x) {
  if (is_module_interface_unit())
    add_module_export(x);
  return keep();
}
@export_entity int f() { return 0; }

consteval decorator_result export_always(info x) {
  add_module_export(x);
  return keep();
}
@export_always int g() { return 0; }	// { dg-error "not a module interface unit" }

consteval { add_module_export(^^f); }	// { dg-error "the translation unit is not a module interface unit" }
consteval { (void) reflect_module!(some.mod); }	// { dg-error "module 'some.mod' is not imported by this translation unit" }
consteval { (void) reflect_module!(:p); }	// { dg-error "'(:p)' names a partition of the current module" }
