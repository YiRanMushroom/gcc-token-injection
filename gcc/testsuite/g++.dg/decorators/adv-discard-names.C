// Adversarial round 1, rule 1: the symbol of a discarded entity has an ABI
// tag of its own and internal linkage.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
using namespace std::meta;

consteval decorator_result dis(info) { return discard(); }
consteval decorator_result caller(info f) {
  return define_outside(^^{ int \id("call_", identifier_of(f))() { return \id(identifier_of(f))(); } });
}
@dis @caller int h() { return 10; }
long h() { return 20; }
int use_h () { return h (); }

consteval decorator_result reader(info v) {
  return define_outside(^^{ int read_gv() { return gv; } });
}
@dis @reader int gv = 1;
long gv = 2;

// { dg-final { scan-assembler "_Z1hB10discarded1v:" } }
// { dg-final { scan-assembler-not "globl\[ \t\]+_Z1hB10discarded1v" } }
// { dg-final { scan-assembler "\n_Z1hv:" } }
// { dg-final { scan-assembler "_ZL2gvB10discarded2:|\n_Z2gvB10discarded2:" } }
// { dg-final { scan-assembler-not "globl\[ \t\]+_Z2gvB10discarded2" } }
