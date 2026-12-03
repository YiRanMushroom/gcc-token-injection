// add_module_export of module reflections (export import of a partition and of
// another module) and of entities of another module (export using, into another
// namespace).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

module;
#include <meta>
export module mr2;
// { dg-module-cmi mr2 }
import :part;
import :impl;
import mr2dep;
import mr2dep2;
using namespace std::meta;
namespace reexp {}
consteval {
  add_module_export(reflect_module!(:part));
  add_module_export(reflect_module!(mr2dep), ^^::);
  add_module_export(^^dep2, ^^reexp);
  add_module_export(^^d2::g);
}
static_assert(reflect_module!(:impl) == reflect_module("mr2:impl"));
export constexpr info part_refl = reflect_module!(:part);
export int use_impl() { return impl_fn(); }
