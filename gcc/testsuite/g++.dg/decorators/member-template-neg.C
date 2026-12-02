// Decorators on members of class templates: a decorator must return std::meta::decorator_result, and add_members applies to a class definition, not to a member (also before the template-head of a member template); a decorator on a member runs per instantiation and its on_finalize may not inject into a namespace
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval token_sequence replace(info) { return ^^{ void g(); }; }
consteval decorator_result adds(info) { return add_members(^^{ void g(); }); }
consteval void to_namespace_fin(info) {
  queue_injection(^^{ int injected_global; });  // { dg-error "a decorator that runs per instantiation may only change its own class" }
}
consteval std::meta::decorator_result to_namespace(std::meta::info) { return std::meta::on_finalize(^^to_namespace_fin); }

template <class T> struct A {
  @replace void f();                    // { dg-error "a decorator must return 'std::meta::decorator_result'" }
  @adds template <class U> void h(U);   // { dg-error "'add_members' applies to the definition of a class" }
  @to_namespace void k();
};
A<int> a;

// { dg-prune-output "use a partial specialization" }
