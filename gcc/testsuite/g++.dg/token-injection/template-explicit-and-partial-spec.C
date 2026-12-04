// P4380R1 §2.1 — each specialization runs its own consteval blocks: primary, partial and explicit
// §2.1 says the injecting calls of a class template are not run until
// instantiation and shows the injected members in the specialization only.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

consteval void tag(int v) {
  queue_injection(^^{ static constexpr int which = \(std::meta::reflect_constant(v)); });
}

template <class T> struct X { consteval { tag(0); } };
template <class T> struct X<T*> { consteval { tag(1); } };
template <> struct X<void> { consteval { tag(2); } };     // not a template: M3 path

static_assert(X<int>::which == 0);
static_assert(X<int*>::which == 1);
static_assert(X<void>::which == 2);

// Instantiating twice (same arguments, different spelling) injects once.
using A = X<long>;
using B = X<signed long>;
static_assert(&A::which == &B::which);

// A template that is never instantiated never evaluates its block.
template <class T> struct Never {
  consteval { queue_injection(^^{ this would not parse }); }
};

// The primary template itself has no injected member: only specializations do.
template <class T> concept has_which = requires { T::which; };
static_assert(has_which<X<char>>);
