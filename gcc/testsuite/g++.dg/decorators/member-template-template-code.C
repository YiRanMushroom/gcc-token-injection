// Decorated member function templates and static data member templates:
// the result is parsed as template code with the parameters of the member
// template in scope (the levels of an enclosing class template bound by
// name) and specialized with the arguments.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }
#include <meta>
using seq = std::meta::token_sequence;
consteval seq same(std::meta::info p) { return declaration_tokens_of(p); }
struct A { int v = 4; };
struct B { int v = 1; int w = 7; };
struct C {
  int base = 100;
  template <class T> @same int f(T t) const { if constexpr (requires { t.w; }) return t.w + base; else return t.v; }
  template <class... Ts> @same int g(Ts... ts) const { return (0 + ... + ts); }
  template <class T> @same static constexpr T sv = T(3);
};
template <class U> struct CT {
  U u;
  template <class T> @same int f(T t) const { if constexpr (requires { t.w; }) return t.w + u; else return t.v; }
};
int main() {
  C c;
  if (c.f(A{}) != 4 || c.f(B{}) != 107 || c.g(1, 2, 3) != 6 || c.g() != 0)
    __builtin_abort ();
  if (CT<int>{5}.f(B{}) != 12 || CT<int>{5}.f(A{}) != 4 || C::sv<int> != 3)
    __builtin_abort ();
}
