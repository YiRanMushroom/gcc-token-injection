// The result of the decorators of a function template specialization is
// parsed as template code (the template parameters in scope) and then
// specialized with the arguments: if constexpr discards, requires
// expressions, packs, dependent names, non-type and template template
// parameters behave as in the template; helpers the result declares are
// specialized with the same arguments.
// { dg-do run }
// { dg-skip-if "needs std::meta::set_body (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using seq = std::meta::token_sequence;
consteval seq same(std::meta::info p) { return declaration_tokens_of(p); }

struct A { int v = 4; using type = long; };
struct B { int v = 1; int w = 7; };

template <class T> @same constexpr int f(T t) {
  if constexpr (requires { t.w; }) return t.w;
  else return t.v;
}
static_assert(f(A{}) == 4);
static_assert(f(B{}) == 7);

template <class... Ts> @same constexpr int g(Ts... ts) { return (0 + ... + ts); }
static_assert(g(1, 2, 3) == 6);
static_assert(g() == 0);

template <class T> @same constexpr int h(T) {
  if constexpr (sizeof(T) > 100) static_assert(false);
  return sizeof(typename T::type);
}
static_assert(h(A{}) == sizeof(long));

template <int N, class T> @same constexpr int nt(T t) { return N * t; }
static_assert(nt<3>(2) == 6);

template <class T> struct Box { T x; };
template <template <class> class TT, class T> @same constexpr T tt(TT<T> b) { return b.x; }
static_assert(tt(Box<int>{5}) == 5);

// A helper declared by the result, which names no template parameter in
// its signature, called from the transformed function.
consteval seq with_helper(std::meta::info f) {
  auto p = parameters_of(f);
  return ^^{
    static constexpr int helper(\(type_of(p[0])) x) { return x.v * 10; }
    constexpr int \(std::meta::id(identifier_of(template_of(f))))(\(type_of(p[0])) x) { return helper(x) + sizeof(T); }
  };
}
template <class T> @with_helper constexpr int hp(T t) { return 0; }
static_assert(hp(A{}) == 40 + sizeof(A));
static_assert(hp(B{}) == 10 + sizeof(B));

int main() {
  if (f(B{}) != 7 || g(1, 2) != 3 || hp(A{}) != 40 + (int) sizeof(A))
    __builtin_abort ();
}
