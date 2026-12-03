// Module reflections in a translation unit that is not a module unit; the
// entities exported by add_module_export are visible; a module reflection
// as a template argument.
// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

#include <meta>
import mr1.core;
using namespace std::meta;

static_assert(current_module() == info{});
static_assert(!is_module_interface_unit());
static_assert(!is_module_implementation_unit());
static_assert(!is_module_partition_unit());
static_assert(module_name_of(reflect_module!(mr1.core)) == "mr1.core");
static_assert(reflect_module!(mr1.core) == reflect_module("mr1.core"));

// Not exported: the module's over(double) is not visible.
int over(double) { return 30; }

template<info R> int tag() { return 1; }

int main() {
  if (hidden_fn() != 1 || over(1) != 2 || over(1.0) != 30 || already() != 8)
    return 1;
  if (S{}.v != 4 || Box<int>{5}.v != 5 || twice(3) != 6 || zero<int> != 5)
    return 2;
  if (green != 1 || Color::red != 0 || Mode::off == Mode::on)
    return 3;
  Int i = 1;
  Ptr<int> p = nullptr;
  static_assert(Small<int> && !Small<double>);
  namespace n = ns1;
  if (var != 7)
    return 4;
  if (tag<reflect_module!(mr1.core)>() + tag<^^int>() != 2)
    return 5;
  return 0;
}
