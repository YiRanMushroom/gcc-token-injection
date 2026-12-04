// Adversarial round 1, rule 10: -finjection-depth=N allows N levels.
// { dg-do compile }
// { dg-prune-output "in token sequence injected here" }
// { dg-options "-std=c++26 -fmetaclass -finjection-depth=3" }

#include <meta>
using namespace std::meta;

template <int N> struct gen_t {
  consteval decorator_result operator()(info c) const {
    if constexpr (N == 0)
      return keep();
    else
      return define_outside(^^{ @gen<(\(std::meta::reflect_constant(N - 1)))> struct \id(identifier_of(c), "x") { }; });	// { dg-error "nested more than 3 deep" }
  }
};
template <int N> constexpr gen_t<N> gen{};

@gen<3> struct A { };		// A, Ax, Axx, Axxx: three levels
static_assert(sizeof(Axxx) == 1);
@gen<4> struct B { };
