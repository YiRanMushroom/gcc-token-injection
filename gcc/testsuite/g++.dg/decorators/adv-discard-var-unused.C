// Adversarial round 1, rule 2: a discarded variable that nothing refers to
// is neither initialized nor emitted.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
using namespace std::meta;

consteval decorator_result dis(info) { return discard(); }
int counter = 0;
int bump() { return ++counter; }
@dis int gv = bump();
int main() {
  if (counter != 0)
    __builtin_abort ();
}
