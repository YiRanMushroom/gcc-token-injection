// P3294R2 §4.5 — a token sequence is an info value but not a reflection of any source construct
// DECISION NEEDED: the paper does not say what existing <meta> queries do when
// handed a token sequence.  Assumed: classification predicates return false.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr auto t = ^^{ int };

static_assert(t != std::meta::info{});
static_assert(t != ^^int);
static_assert(!is_type(t));
static_assert(!is_namespace(t));
static_assert(!is_variable(t));
static_assert(!is_function(t));
static_assert(!has_identifier(t));
