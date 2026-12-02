// A per-instantiation void decorator may only change its own class: injecting into a namespace is an error (without -fdecorator-eager-instantiation); queue_injection (cls, ...) adds only friend declarations; injecting into another class, or into a class from a consteval block, is an error
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval void to_namespace(info cls) {
  queue_injection(^^{ int injected_global; });  // { dg-error "a decorator that runs per instantiation may only change its own class" }
}
template <class T> @to_namespace struct A { T v; };
A<int> a;

consteval void member(info cls) {
  queue_injection(cls, ^^{ int extra; });  // { dg-error "only friend declarations can be added to a complete class" }
}
template <class T> @member struct B { T v; };
B<int> b;

struct Other { };
consteval void other(info cls) {
  queue_injection(^^Other, ^^{ friend void f(Other); });  // { dg-error "allowed only from a decorator of that class" }
}
@other struct C { };

consteval { queue_injection(^^Other, ^^{ friend void g(Other); }); }  // { dg-error "allowed only from a decorator of that class" }

// { dg-prune-output "injects into the class" }
// { dg-prune-output "in token sequence injected here" }
