// Instantiation order for void decorators: completing a specialization named as a template argument is an implicit instantiation; if it is ill-formed there, that is an error
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass -fdecorator-eager-instantiation" }

#include <meta>
#include <functional>

consteval void hashable(std::meta::info cls) {
  std::meta::queue_injection(^^{
    template <> struct std::hash<\(cls)> {
      std::size_t operator()(const \(cls)&) const { return 0; }
    };
  });
}
template <class T> @hashable struct Box { T v; };  // { dg-error "incomplete type" }

struct S;
using H = std::hash<Box<S>>;
