// Decorators after the template-head of a member function template of a class template (as of a plain class): a void one runs per used specialization, a replacing one transforms each specialization
// { dg-do run }
// { dg-skip-if "needs std::meta::set_body (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <cstdio>

using namespace std::meta;

struct mark {
  int n;
  consteval decorator_result operator()(info f) const { annotate(f, reflect_constant(n)); return keep(); }
};
// The result is template code with the parameters of the member template
// in scope (decorator-grammar): no template-head of its own.
consteval token_sequence twice(info) {
  return ^^{ int g(U u) const { return 2 * u; } };
}

template <class T> struct M {
  T base;
  template <class U> @mark{ 4 } int h(U u) const { return base + u; }
  template <class U> @twice int g(U u) const { return u; }
};
struct P {
  template <class U> @mark{ 5 } int h(U u) const { return u; }
  template <class U> @twice int g(U u) const { return u; }
};

int main() {
  M<int> m{ 1 };
  P p;
  int a = m.h(2), b = p.h(3), c = m.g(4), d = p.g(5);
  constexpr auto am = annotations_of_with_type(^^M<int>::h<int>, ^^int).size();
  constexpr auto ap = annotations_of_with_type(^^P::h<int>, ^^int).size();
  std::printf("%d %d %d %d %zu %zu\n", a, b, c, d, am, ap);
  if (a != 3 || b != 3 || c != 8 || d != 10 || am != 1 || ap != 1)
    __builtin_abort();
}
// { dg-output "3 3 8 10 1 1" }
