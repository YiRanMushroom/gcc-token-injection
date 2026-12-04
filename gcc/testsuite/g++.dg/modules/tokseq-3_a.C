// Decorators exported from a module, applied in the importer to classes,
// functions and class templates; decorator macros; a class modified in
// the module (add_members, add_base, annotate; a member discarded by its
// own decorator); on_derived attached in the module; annotations of
// imported entities added in the importer; consteval blocks; a class
// template with a member consteval block instantiated in the importer.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fmetaclass" }

module;
#include <meta>
export module deco;
// { dg-module-cmi deco }
export using seq = std::meta::token_sequence;
using namespace std::meta;
using std::meta::info;

consteval int ndata(info c) {
  return nonstatic_data_members_of(c, access_context::unchecked()).size();
}
// decorators returning decorator_result
export consteval decorator_result add_z(info) { return add_members(^^{ int z = 3; }); }
export consteval decorator_result count(info c) {
  return add_members(^^{ static constexpr int n = \(std::meta::reflect_constant(ndata(c))); });
}
export consteval decorator_result outside(info e) {
  return define_outside(^^{ constexpr int \(id(identifier_of(e), "_out")) = 11; });
}
consteval void fin(info e) { queue_injection(^^{ constexpr int \(id(identifier_of(e), "_fin")) = 12; }); }
export consteval decorator_result finalize(info e) { return on_finalize(^^fin); }
consteval decorator_result completing_fn(info c) {
  return add_members(^^{ static constexpr bool completed = true; });
}
export consteval decorator_result completing(info) { return on_class_completing(^^completing_fn); }
consteval decorator_result def_fn(info f) {
  return define_outside(^^{ constexpr bool \(id(identifier_of(f), "_defined")) = true; });
}
export consteval decorator_result on_def(info) { return on_definition(^^def_fn); }
consteval decorator_result derived_fn(info d) {
  return add_members(^^{ static constexpr const char *registered_as = \(str_lit(display_string_of(d))); });
}
export consteval decorator_result registry_root(info) { return on_derived(^^derived_fn); }
consteval decorator_result inst_fn(info s) {
  return add_members(^^{ static constexpr int inst = \(std::meta::reflect_constant(ndata(s))); });
}
export consteval decorator_result per_inst(info) { return on_instantiation(^^inst_fn); }
consteval decorator_result dropped(info) { return discard(); }

// decorator macro
export consteval seq value_is(seq args, info target) {
  return ^^{ @outside @add_z };
}

// A class decorated / modified in the exporting module.
export struct Extra { int e = 5; virtual int ev() const { return e; } };
export @add_z @count struct Mod {
  int x = 1;
  @dropped int gone() const { return 2; }	// not a data member: adversarial round 1, rule 7
  consteval {
    add_base(^^Mod, ^^Extra);
    annotate(^^Mod, reflect_constant(42));
  }
};
export @registry_root struct Root { virtual ~Root() = default; };

// class template with member consteval block injecting per specialization
export template <class T> struct Box {
  T t;
  consteval {
    queue_injection(^^{ static constexpr int size = \(std::meta::reflect_constant((int) sizeof(T))); constexpr T twice() const { return t + t; } });
  }
};
