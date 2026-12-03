// Symbol names of added members: two translation units add different
// nested classes S::Node.  Each Node carries its own content tag, so do
// its members, its virtual table and type information, and use (S::Node),
// which both define (without the tags it would be defined twice).
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -O0 -save-temps" }
// { dg-additional-sources "added-hash-node-b.C" }

#include <meta>

static consteval std::meta::token_sequence
node ()
{
  return ^^{
    struct Node {
      int a;
      virtual int get () const { return a + 1; }
    };
  };
}

#include "added-hash-node.h"

int use (S::Node n) { return n.get (); }

int b_use ();

int
main ()
{
  S::Node n;
  n.a = 1;
  if (use (n) != 2 || b_use () != 30)
    __builtin_abort ();
}

// { dg-final { scan-assembler "_Z3useN1S4NodeB19inja25f043d2220f0aeE:" } }
// { dg-final { scan-assembler "_ZTVN1S4NodeB19inja25f043d2220f0aeE:" } }
// { dg-final { scan-assembler "_ZNK1S4NodeB19inja25f043d2220f0ae3getEv:" } }
