// Symbol names of added members and discarded entities: an added member
// function that its own decorator discards has internal linkage and the
// ABI tag "discardedN" only (it needs no content tag); a function that the
// decorator generated still calls it; an added member next to it keeps its
// content tag.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmetaclass -O0" }

#include <meta>
using namespace std::meta;

consteval decorator_result dis (info) { return discard (); }
consteval decorator_result caller (info f)
{
  return define_outside (^^{
    int \id("call_", identifier_of (f)) (const S &s) { return s.\id(identifier_of (f)) (); }
  });
}

struct S {
  int x = 1;
  consteval {
    queue_injection (^^{
      @dis @caller int f () const { return x + 10; }
      int kept () const { return x + 20; }
    });
  }
};

int use (const S &s) { return call_f (s) + s.kept (); }

// { dg-final { scan-assembler "_ZNK1S1fB10discarded1Ev:" } }
// { dg-final { scan-assembler-not "globl\[ \t\]+_ZNK1S1fB10discarded1Ev" } }
// { dg-final { scan-assembler-not "_ZNK1S1fB\[0-9\]+discarded1B19inj" } }
// { dg-final { scan-assembler-not "_ZNK1S1fB19inj" } }
// { dg-final { scan-assembler "_ZNK1S4keptB19inj\[0-9a-f\]{16}Ev:" } }
