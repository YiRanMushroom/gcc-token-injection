// Adversarial round 1, rule 7 (reproducer 12): discarding an unscoped
// enumeration unbinds its enumerators too; the names may be declared again.
// Generated code may still use the enumeration.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
using namespace std::meta;

consteval decorator_result dis_alias(info e) {
  return define_outside(^^{ using Old_E = \(e); constexpr int old_b = (int) \(e)::B; }).with_next(discard());
}

@dis_alias enum E { A = 1, B };
enum E2 { A2, B };		// B again
enum E { Z = 5 };		// E again

static_assert(old_b == 2);
static_assert(B == 1 && Z == 5);
static_assert((int) Old_E::A == 1);

int main() { }
