// P3294R2 §4 — tokens are neither parsed nor looked up where the literal is written
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

// None of these names are declared; none of this is grammatical.
constexpr auto t1 = ^^{ no_such_type no_such_var = no_such_fn(1, 2); };
constexpr auto t2 = ^^{ class class return return 1 2 3 . . . };
constexpr auto t3 = ^^{ template <typename> struct ; else };

// Inside a template the tokens are not subject to two-phase lookup either.
template <class T>
consteval std::meta::token_sequence in_template() {
  return ^^{ T::nonexistent<<<>>> typename typename };
}
static_assert(in_template<int>() == in_template<int>());
