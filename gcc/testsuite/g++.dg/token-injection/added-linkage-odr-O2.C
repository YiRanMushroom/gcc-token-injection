// added-linkage-odr.C at -O2 (inlining).  Linkage of added member functions
// across translation units: both add
// members with the same names and different bodies to the same class (and
// this one adds a member the other does not), which is not an ODR
// violation since they have internal linkage; each translation unit calls
// its own.  A static local variable in an added function is per
// translation unit.  call_later<Shared> is an external COMDAT function
// whose copies call the member of their own object; the linker keeps one
// of them (when it is not inlined), so it links and gives one of the two.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -O2" }
// { dg-additional-sources "added-linkage-odr-b.cc" }

#include "added-linkage-odr.h"

int Shared::at_brace () const { return x + 100; }

consteval {
  std::meta::queue_injection (^^Shared, ^^{
    int later () const { return x + 1000; }
    static int counter () { static int n = 0; return ++n; }
    int only_in_a () const { return 7; }
  });
}

int from_b (const Shared &);
int template_from_b (const Shared &);
int at_brace_from_b (const Shared &);

int
main ()
{
  Shared s;
  if (s.at_brace () != 110 || s.later () != 1010 || s.only_in_a () != 7)
    __builtin_abort ();
  // Each translation unit has its own function and its own static local.
  if (Shared::counter () != 1 || Shared::counter () != 2)
    __builtin_abort ();
  if (from_b (s) != 210 + 2010 + 101)
    __builtin_abort ();
  if (Shared::counter () != 3)
    __builtin_abort ();
  // call_later<Shared>: one of the two (or, inlined, each its own).
  int t = call_later (s), u = template_from_b (s);
  if ((t != 1010 && t != 2010) || (u != 1010 && u != 2010))
    __builtin_abort ();
  int v = call_at_brace (s), w = at_brace_from_b (s);
  if ((v != 110 && v != 210) || (w != 110 && w != 210))
    __builtin_abort ();
}
