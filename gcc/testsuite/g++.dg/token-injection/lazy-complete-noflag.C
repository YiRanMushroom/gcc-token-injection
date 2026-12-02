// Without -ftoken-injection a class is complete at its closing brace, as
// before (compare lazy-complete-lookup.C): the member function body only
// sees h (long), and a class cannot be modified afterwards.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection" }

#include <meta>

int h (long) { return 0; }

struct C {
  int f () const { return h (0); }
};

int h (int) { return 1; }

static_assert (std::meta::is_complete_type (^^C));
static_assert (sizeof (C) == 1);

int
main ()
{
  C c;
  if (c.f () != 0)
    __builtin_abort ();
}
