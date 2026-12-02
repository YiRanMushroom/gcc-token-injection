// Token reflections of imported entities are not available; a function
// removed by its own decorator in the module is not visible.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fmetaclass -ftoken-reflections" }

module;
#include <meta>
export module sb8;
// { dg-module-cmi sb8 }
using namespace std::meta;
consteval decorator_result new_body(info f) { set_body(f, ^^{ { return 42; } }); return keep(); }
consteval decorator_result init7(info v) { set_initializer(v, ^^{ = 7 }); return keep(); }
consteval decorator_result drop(info f) { remove(f); return keep(); }
export @new_body inline int f() { return 1; }
export @init7 constexpr int v = 1;
export @drop int gone(int) { return 0; }
