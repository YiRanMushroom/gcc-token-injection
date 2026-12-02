// Deferred class completion: the scope of a pending class is entered again
// when it is completed; what finish_struct adds to it (the copies of the
// enumerators of `using enum', inherited constructors) and the overload
// sets of its member functions and using-declarations behave as at the
// closing brace.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

struct Base
{
  int q;
  Base (int x) : q (x) { }
  Base (int x, int y) : q (x + y) { }
  int f (int) const { return 1; }
};

struct E
{
  enum class id { a = 3, b };
  using enum id;
  id x = b;
  int g (int) const { return 10; }
  int g (long) const { return 20; }
};

struct D : Base
{
  using Base::Base;
  using Base::f;
  D () : Base (7) { }
  int f (long) const { return 2; }
  int h () const { return f (0) + f (0L); }
};

int
main ()
{
  E e;
  if (e.x != E::b || int (E::a) != 3 || e.g (0) != 10 || e.g (0L) != 20)
    __builtin_abort ();
  D d1 (4), d2 (1, 2), d3;
  if (d1.q != 4 || d2.q != 3 || d3.q != 7 || d1.h () != 3)
    __builtin_abort ();
}
