// Decorators on members of class templates: replacing decorators (also before the template-head of a member template) are not implemented; a void decorator on a member runs per instantiation and may not inject into a namespace
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval token_sequence replace(info) { return ^^{ void g(); }; }
consteval void mark(info) { }
consteval void to_namespace(info) {
  queue_injection(^^{ int injected_global; });  // { dg-error "a decorator that runs per instantiation may only change its own class" }
}

template <class T> struct A {
  @replace void f();                    // { dg-error "decorators that replace a member of a class template are not implemented yet" }
  @replace template <class U> void h(U);  // { dg-error "decorators that replace a member of a class template are not implemented yet" }
  @to_namespace void k();
};
A<int> a;

// { dg-prune-output "runs on the member of each instantiation" }
// { dg-prune-output "allows this injection" }
