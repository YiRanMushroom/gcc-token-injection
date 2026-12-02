// X2 decorators round 2 exit — template <class T> @m constexpr T v = ...: each specialization (v<int>, v<double>) is transformed when it is named; the prototype is the specialization as written
// { dg-do run }
// { dg-skip-if "needs std::meta::set_initializer (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

using seq = std::meta::token_sequence;

// Doubles the value; the specialization as written is the prototype, usable
// in a constant expression.
consteval seq doubled(std::meta::info v) {
  auto name = std::meta::id(identifier_of(template_of(v)));
  return ^^{ constexpr \(remove_const(type_of(v))) \(name) = 2 * \(v); };
}

template <class T>
@doubled constexpr T pi = T(3.14159);

static_assert(pi<int> == 6);
static_assert(pi<double> == 2 * 3.14159);
static_assert(std::is_same_v<decltype(pi<long>), const long>);

// The written declaration, re-emitted with the template parameter bound.
consteval seq same(std::meta::info v) { return declaration_tokens_of(v); }
template <class T>
@same constexpr T zero = T();
static_assert(zero<int> == 0 and zero<char> == 0);

int main() {
  double d = pi<double>;
  if (d < 6.28 or d > 6.29 or pi<int> != 6) __builtin_abort();
}
