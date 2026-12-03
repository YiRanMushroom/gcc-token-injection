// The motivating use: a named module that wraps a library header included
// in its global module fragment, exporting every member of the library's
// namespace (overloaded functions, a class, a class template, a variable
// template, enumerations, an alias, nested namespaces, recursively, a
// namespace alias, a concept, a function template, a variable).  Also
// entities of the global module exported into another namespace, and from
// consteval blocks in a class body and in a function body.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

module;
#include <meta>
#include "modrefl-4.h"
export module lib;
// { dg-module-cmi lib }
using namespace std::meta;

// add_module_export of a namespace of the global module exports its name
// only: recurse for its members.
consteval void export_all(info ns) {
  for (info m : members_of(ns, access_context::unchecked())) {
    if (has_identifier(m) && (identifier_of(m) == "not_wrapped"
			      || identifier_of(m).starts_with("from_")))
      continue;
    add_module_export(m);
    if (is_namespace(m) && !is_namespace_alias(m))
      export_all(m);
  }
}
consteval { export_all(^^::lib); }

// Into another namespace: as 'export using lib::Point;' written in wrap,
// and 'export namespace da = lib::detail;' for the alias.
namespace wrap { }
consteval {
  add_module_export(^^lib::Point, ^^wrap);
  add_module_export(^^lib::dalias, ^^wrap);
  add_module_export(^^lib::not_wrapped, ^^wrap);
}

struct Exporter {
  consteval { add_module_export(^^lib::from_class_body, ^^wrap); }
};
inline void exporter() {
  consteval { add_module_export(^^lib::from_function_body); }
}
