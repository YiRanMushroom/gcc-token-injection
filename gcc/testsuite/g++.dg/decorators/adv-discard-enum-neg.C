// Adversarial round 1, rule 7: the enumerators of a discarded unscoped
// enumeration are not found any more.
// { dg-do compile }
// { dg-prune-output "in token sequence injected here" }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
using namespace std::meta;

consteval decorator_result dis(info) { return discard(); }
@dis enum E { A = 1, B };
int a = A;			// { dg-error "'A' was not declared in this scope" }
