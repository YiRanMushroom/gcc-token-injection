// Class templates decorated in a module (decorators after the
// template-head, on_instantiation, on_derived) instantiated in the
// importer; members removed in a hook and in a consteval block; a
// function template with a decorator after the template-head.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fmetaclass" }

module;
#include <meta>
export module tm;
// { dg-module-cmi tm }
using namespace std::meta;
using std::meta::info;

consteval int ndata(info c) {
  return nonstatic_data_members_of(c, access_context::unchecked()).size();
}
consteval decorator_result add_z(info) { return add_members(^^{ int z = 3; }); }
consteval decorator_result inst_fn(info s) {
  return add_members(^^{ static constexpr int inst = \(ndata(s)); });
}
consteval decorator_result per_inst(info) { return on_instantiation(^^inst_fn); }
consteval decorator_result mem_fn(info m) {
  return define_outside(^^{ });
}
consteval decorator_result derived_fn(info d) {
  return add_members(^^{ static constexpr int derived_from_root = 1; });
}
consteval decorator_result registry_root(info) { return on_derived(^^derived_fn); }

// decorators after the template-head: per specialization in the importer
export template <class T> @add_z struct TA { T t; };
// on_instantiation attached in the module
export @per_inst template <class T> struct TI { T a, b; };
// on_derived on a class template
export @registry_root template <class T> struct RootT { T r; };
export @registry_root struct Root { int r; };

// removed member function and nested type, removed in a hook
consteval void rm_hook(info c) {
  remove(members_of(c, access_context::unchecked())[0]);
}
consteval decorator_result rm_first(info) { return on_class_completing(^^rm_hook); }
export @rm_first struct R { constexpr int first() const { return 1; } constexpr int second() const { return 2; } };
export struct R2 {
  using gone_t = int;
  void gone_f();
  int keep = 4;
  consteval { remove(^^R2::gone_t); remove(^^R2::gone_f); }
};

// a function template with a decorator after the template-head: runs on
// each specialization used, in the importer
consteval decorator_result mark(info) {
  return define_outside(^^{ constexpr bool used_fid = true; });
}
export template <class T> @mark T fid(T t) { return t; }
