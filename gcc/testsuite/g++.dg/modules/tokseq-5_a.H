// Macros and decorators in a header unit.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodule-header -freflection -ftoken-injection -fproc-macro -fmetaclass" }
// { dg-module-cmi {} }

#include <meta>
using seq = std::meta::token_sequence;
using std::meta::info;

consteval seq sq(seq, seq a) { return ^^{ ((\(a)) * (\(a))) }; }
consteval seq getv(seq r, seq) { return ^^{ \(r).v }; }
consteval seq twice_impl(seq, seq a) { return ^^{ (\(a)) * 2 }; }
[[=std::meta::macro_expr(^^twice_impl)]] decltype(auto) twice(int) = default;
struct W { int v; };
consteval seq inc_impl(seq r, seq) { return ^^{ \(r).v + 1 }; }
[[=std::meta::macro_expr(^^inc_impl)]] decltype(auto) operator++(W, int) = default;
template <class T> constexpr int waiting(T t) { return t.getv!() + 1; }

consteval std::meta::decorator_result add_z(info) { return std::meta::add_members(^^{ int z = 3; }); }
consteval std::meta::decorator_result derived_fn(info d) {
  return std::meta::add_members(^^{ static constexpr int derived_from_root = 1; });
}
consteval std::meta::decorator_result registry_root(info) { return std::meta::on_derived(^^derived_fn); }
consteval seq zmacro(seq, info) { return ^^{ @add_z }; }

@add_z struct HZ { int a; };
@registry_root struct HRoot { int r; };
consteval std::meta::decorator_result dis(info) { return std::meta::discard(); }
struct HMod {
  int x = 1;
  @dis int gone() const { return 2; }	// not a data member: adversarial round 1, rule 7
  consteval {
    std::meta::annotate(^^HMod, std::meta::reflect_constant(42));
  }
};
template <class T> @add_z struct HT { T t; };
