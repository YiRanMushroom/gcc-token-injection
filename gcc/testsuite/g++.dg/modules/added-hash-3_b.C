// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection" }

import addhash3;

int
main ()
{
  Box<long> b { 5 };
  if (b.get () != 6 || use_int () != 4)
    __builtin_abort ();
}
