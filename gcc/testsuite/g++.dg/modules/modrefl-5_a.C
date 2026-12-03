// add_module_export exports only what it is given: a namespace by name
// (not its members), one function of an overload set, of this module and
// of the global module.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

module;
#include <meta>
#include "modrefl-4.h"
export module mr5;
// { dg-module-cmi mr5 }
using namespace std::meta;

namespace ns1 { int inner() { return 6; } }
int over(int) { return 2; }
int over(double) { return 3; }
int impl_only() { return 4; }

consteval bool has_int_parm(info f) {
  return is_function(f) && type_of(parameters_of(f)[0]) == ^^int;
}

consteval {
  add_module_export(^^ns1);
  add_module_export(^^lib);
  for (info m : members_of(^^lib, access_context::unchecked()))
    if (has_identifier(m) && identifier_of(m) == "add" && has_int_parm(m))
      add_module_export(m);
  for (info m : members_of(^^::, access_context::unchecked()))
    if (has_identifier(m) && identifier_of(m) == "over" && has_int_parm(m))
      add_module_export(m);
}
