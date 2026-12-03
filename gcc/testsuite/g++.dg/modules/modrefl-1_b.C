// Module reflections in a module implementation unit.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

module;
#include <meta>
module mr1.core;
using namespace std::meta;

static_assert(module_name_of(current_module()) == "mr1.core");
static_assert(current_module() == reflect_module!(mr1.core));
static_assert(!is_module_interface_unit());
static_assert(is_module_implementation_unit());
static_assert(!is_module_partition_unit());

int impl_only() { return 9; }
consteval {
  try { add_module_export(^^impl_only); throw 0; }
  catch (std::meta::exception &e) {
    if (std::string_view(e.what()).find("not a module interface unit")
	== std::string_view::npos)
      throw 1;
  }
}
int use_impl() { return impl_only(); }
