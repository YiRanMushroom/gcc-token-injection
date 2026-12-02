// Decorated operator function templates: an operator expression uses the
// transformed form of the selected specialization exactly like a call
// (also the discard and re-resolution rule); member operator() and
// operator[] templates (operator-function-ids are renamed like names).
// { dg-do run }
// { dg-skip-if "needs std::meta::set_body (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using seq = std::meta::token_sequence;

template <class T> struct W { T v; };

consteval seq plus1000(std::meta::info f) {
  auto p = parameters_of(f);
  return ^^{
    constexpr \(return_type_of(f)) operator+(\(type_of(p[0])) a, \(type_of(p[1])) b)
    { return a.v + b.v + 1000; }
  };
}
template <class T> @plus1000 constexpr T operator+(W<T> a, W<T> b) { return a.v + b.v; }

constexpr W<int> x{1}, y{2};
static_assert(operator+(x, y) == 1003);
static_assert(x + y == 1003);

template <class T> constexpr int sum(T a, T b) { return a + b; }
static_assert(sum(x, y) == 1003);

// The transformed form does not accept the operands: discarded, the
// resolution is redone among the other candidates.
struct VB { int v; };
struct V : VB {};
consteval seq reject(std::meta::info f) {
  return ^^{ constexpr int operator-(\(type_of(parameters_of(f)[0])) a, int) { return 0; } };
}
template <class T> @reject constexpr int operator-(T a, T b) { return a.v - b.v; }
constexpr int operator-(VB a, VB b) { return a.v - b.v + 100; }
static_assert(V{{5}} - V{{2}} == 103);

consteval seq call1000(std::meta::info f) {
  return ^^{ constexpr int operator()(\(type_of(parameters_of(f)[0])) a) const { return a + 1000; } };
}
consteval seq sub1000(std::meta::info f) {
  return ^^{ constexpr int operator[](\(type_of(parameters_of(f)[0])) a) const { return a + 2000; } };
}
consteval seq mplus(std::meta::info f) {
  return ^^{ constexpr int operator+(\(type_of(parameters_of(f)[0])) a) const { return a + 3000; } };
}
struct F {
  template <class T> @call1000 constexpr int operator()(T a) const { return a; }
  template <class T> @sub1000 constexpr int operator[](T a) const { return a; }
  template <class T> @mplus constexpr int operator+(T a) const { return a; }
};
constexpr F f{};
static_assert(f(1) == 1001);
static_assert(f.operator()(1) == 1001);
static_assert(f[1] == 2001);
static_assert(f.operator[](1) == 2001);
static_assert(f + 1 == 3001);

int main() {
  if (x + y != 1003 || f(2) != 1002 || f[2] != 2002 || f + 2 != 3002)
    __builtin_abort ();
}
