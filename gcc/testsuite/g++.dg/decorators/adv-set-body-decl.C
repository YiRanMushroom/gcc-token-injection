// Adversarial round 1, rule 6b: set_body and set_initializer on a
// declaration that has no definition yet supply one: a namespace-scope
// function declaration, a variable declared extern, a member function
// declared in its class.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
using namespace std::meta;

consteval decorator_result sb(info f) { set_body(f, ^^{ { return 42; } }); return keep(); }
consteval decorator_result si(info v) { set_initializer(v, ^^{ = 42 }); return keep(); }

@sb int f3();
@sb int f4(int x);
@si extern int v3;
struct M { @sb int g(); @sb static int s(); };

int main() {
  if (f3() != 42 || f4(1) != 42 || v3 != 42 || M{}.g() != 42 || M::s() != 42)
    __builtin_abort ();
}
