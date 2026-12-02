// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection" }

import lazyc;

int
main ()
{
  P p;
  if (p.get () != 42 || sizeof (P) != 2 * sizeof (int))
    __builtin_abort ();
  if (make_q ().twice () != 10)
    __builtin_abort ();
}
