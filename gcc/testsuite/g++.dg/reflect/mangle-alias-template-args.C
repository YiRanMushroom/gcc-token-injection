// Reflections of alias template specializations mangle with their template
// arguments (ta <prefix> <source-name> <template-args> _ <type>): two
// specializations of an alias template that denote the same type are
// different reflections, so different template arguments.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -O0" }

#include <meta>

template <class T> using Ignored = int;
template <class T> using Same = T;
template <std::meta::info> void f () { }

void
g ()
{
  f<^^Ignored<int>> ();
  f<^^Ignored<float>> ();
  f<^^Same<long>> ();
  f<^^Same<char>> ();
}

// { dg-final { scan-assembler "_Z1fILDmta7IgnoredIiE_iEEvv:" } }
// { dg-final { scan-assembler "_Z1fILDmta7IgnoredIfE_iEEvv:" } }
// { dg-final { scan-assembler "_Z1fILDmta4SameIlE_lEEvv:" } }
// { dg-final { scan-assembler "_Z1fILDmta4SameIcE_cEEvv:" } }
