// Deferred class completion does not apply to class templates, their
// specializations, local classes, unnamed classes and closure types: they
// are complete at their closing brace (or when instantiated), as before.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

int h (long) { return 0; }

template <class T> struct X { int f () const { return h (0); } };
template <> struct X<char> { int f () const { return h (0); } };
struct { int f () const { return h (0); } } unnamed;
auto lambda = [] { return h (0); };

int
local ()
{
  struct L { int f () const { return h (0); } };
  return L ().f ();
}

int h (int) { return 1; }

static_assert (std::meta::is_complete_type (^^X<char>));

int
main ()
{
  // X<int> is instantiated here, but the template's body was parsed at
  // its definition: h (long).
  if (X<int> ().f () != 0 || X<char> ().f () != 0)
    __builtin_abort ();
  if (unnamed.f () != 0 || lambda () != 0 || local () != 0)
    __builtin_abort ();
}
