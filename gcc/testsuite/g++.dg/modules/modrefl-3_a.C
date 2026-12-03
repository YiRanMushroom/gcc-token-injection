// add_module_export from a decorator that exports its own entity
// (functions, variables, classes, function, class and variable templates,
// aliases, namespaces, new and reopened, nested), and from consteval blocks
// in a class body and in a function body (the effect is at namespace
// scope).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

module;
#include <meta>
export module mr3;
// { dg-module-cmi mr3 }
using namespace std::meta;

// The idiom: a no-op outside a module interface unit.
export consteval decorator_result export_entity(info x) {
  if (is_module_interface_unit())
    add_module_export(x);
  return keep();
}

@export_entity int dfn() { return 1; }
@export_entity int dvar = 2;
@export_entity struct DS { int v = 3; };
@export_entity template<class T> struct DT { T v; };
@export_entity template<class T> T tw(T x) { return x + x; }
@export_entity template<class T> constexpr T vt = T(1);
@export_entity using Al = int;
@export_entity namespace dns { int x; }
@export_entity namespace dns2::inner { }
namespace reopened { }
@export_entity namespace reopened { }

int from_class();
int from_fn();
struct Holder {
  consteval { add_module_export(^^from_class); }
};
inline void f() {
  consteval { add_module_export(^^from_fn); }
}
int from_class() { return 4; }
int from_fn() { return 5; }
