// set_body, set_initializer (variables, data members, static data members,
// default arguments), replace and discard by an entity's own decorators in
// a module interface: importers see the new bodies, initializers and
// default arguments, the replacement functions and not the discarded
// ones.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fmetaclass -ftoken-reflections" }

module;
#include <meta>
export module sb;
// { dg-module-cmi sb }
using namespace std::meta;
using std::meta::info;

consteval decorator_result new_body(info f) { set_body(f, ^^{ { return 42; } }); return keep(); }
consteval decorator_result init7(info v) { set_initializer(v, ^^{ = 7 }); return keep(); }
consteval decorator_result numbered(info f) {
  int i = 0;
  for (info p : parameters_of(f))
    set_initializer(p, ^^{ = 10 + \(std::meta::reflect_constant(i++)) });
  return keep();
}
consteval decorator_result widen(info f) {
  token_sequence body = body_tokens_of(function_body_of(f));
  return replace(^^{ long \id(identifier_of(f)) (long x) \tokens(body) });
}
consteval decorator_result drop(info) { return discard(); }

// set_body: namespace-scope functions (inline and not), a member function
export @new_body inline int f_inline() { return 1; }
export @new_body int f_out() { return 1; }
export struct S {
  @new_body int m() const { return 1; }
  @init7 int d = 1;
  @init7 static constexpr int s = 1;
};
// set_initializer: a namespace-scope variable
export @init7 constexpr int v = 1;
// default arguments set by set_initializer
export @numbered int h(int a, int b) { return a * 100 + b; }
// a function template whose decorator after the template-head sets the body
export template <class T> @new_body T tf(T) { return 0; }

// a namespace-scope function replaced by its own decorator (the
// replacement is exported with it)
export @widen int twice(int x) { return 2 * x; }
// discarded (not exported)
@drop int gone(int) { return 0; }
// not exported, replaced
@widen int local_twice(int x) { return 2 * x; }
export long use_local() { return local_twice(21L); }
