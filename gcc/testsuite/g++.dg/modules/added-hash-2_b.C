// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection" }

import "added-hash-2_a.H";

int
main ()
{
  H h;
  if (h.added () != 6 || H::sdm != 7)
    __builtin_abort ();
}
