// Replace at instantiation: a decorated class template in a module
// interface; an importer instantiates it and the on_instantiation hook
// replaces the specialization (or a member of it) there.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -fmetaclass" }

module;
#include <meta>
export module mt11;
// { dg-module-cmi mt11 }
using namespace std::meta;
int internal (int x) { return x * 10; }
export int ex (int x) { return x + 1; }
consteval decorator_result per_arg (info spec) {
  if (template_arguments_of (spec)[0] == ^^int)
    return replace (^^{
      struct Box {
	long wide = ex (1) + internal (2) + \(^^internal) (3);
	int get () const { return (int) wide; }
      };
    });
  return keep ();
}
consteval decorator_result hooked (info) { return on_instantiation (^^per_arg); }
export @hooked template <class T> struct Box { T v; int get () const { return 1; } };

consteval decorator_result widen (info m) {
  if (template_arguments_of (parent_of (m))[0] == ^^int)
    return replace (^^{ long long \id(identifier_of (m)); });
  return keep ();
}
consteval decorator_result drop (info m) {
  if (template_arguments_of (parent_of (m))[0] == ^^char)
    return discard ();
  return keep ();
}
export template <class T> struct S { @widen T x; @drop int h () const { return 7; } };
// Declared after the template: not seen by the tokens in this unit; in an
// importer the lookup mark does not apply (KNOWN_ISSUES 500, 543).
int late (int) { return 1000; }
