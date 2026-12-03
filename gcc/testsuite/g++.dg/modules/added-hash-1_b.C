// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection" }

import addhash;

int
main ()
{
  P p;
  P::Nested n;
  if (p.at_brace () != 4 || P::stat () != 40 || p.tmpl (1L) != 4
      || hidden (p) != 6 || p.out_of_class () != 103 || p.later () != 5
      || P::sdm != 9 || n.n != 11 || use_in_module () != 9)
    __builtin_abort ();
}
