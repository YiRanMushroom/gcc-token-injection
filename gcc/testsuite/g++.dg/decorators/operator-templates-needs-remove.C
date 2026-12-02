// (needs std::meta::remove and define_outside: the decorator changes the
// signature of the selected specialization) Decorated operator function
// templates: the transformed form does not accept the operands, it is
// discarded and the resolution is redone among the other candidates.  The
// rest of the original test is operator-templates.C (set_body).
// { dg-do run }
// { dg-skip-if "needs std::meta::remove and define_outside (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using seq = std::meta::token_sequence;

struct VB { int v; };
struct V : VB {};
consteval seq reject(std::meta::info f) {
  return ^^{ constexpr int operator-(\(type_of(parameters_of(f)[0])) a, int) { return 0; } };
}
template <class T> @reject constexpr int operator-(T a, T b) { return a.v - b.v; }
constexpr int operator-(VB a, VB b) { return a.v - b.v + 100; }
static_assert(V{{5}} - V{{2}} == 103);

int main() { }
