// Deferred class completion and nested classes: a nested class is left
// pending at its own closing brace like any other.  A data member of its
// type completes it at once (the enclosing class's layout needs it);
// otherwise it stays pending after the enclosing class is completed, and
// members may still be added to it.  Completing a nested class completes
// the enclosing pending classes first.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

using std::meta::queue_injection;

struct C {
  struct N { int a = 1; };
  struct M { int b = 2; };
  M m;					// completes M
  int f () const { return m.b; }
  struct L {
    int g () const { return sizeof (C); }	// C complete when parsed
  };
};

C c;					// completes C, not N

consteval { queue_injection (^^C::N, ^^{ int extra = 5; }); }
static_assert (sizeof (C::N) == 2 * sizeof (int));
static_assert (sizeof (C) == sizeof (int));

// A nested class that the enclosing one does not need, completed first by
// a use of it.
struct O { struct I { int i = 3; }; int o = 4; };
consteval { queue_injection (^^O::I, ^^{ int j = 6; }); }	// O:: completes O
consteval { queue_injection (^^O, ^^{ int p () const { return o; } }); }

// The member function bodies of nested classes are parsed when the class
// they belong to is complete.
struct P {
  struct Q { int q () const { return P::k + sizeof (P); } };
  static constexpr int k = 7;
  int pad[3];
};

int
main ()
{
  C::N n;
  if (n.a != 1 || n.extra != 5 || c.f () != 2)
    __builtin_abort ();
  C::L l;
  if (l.g () != sizeof (int))
    __builtin_abort ();
  O::I i;
  O o;
  if (i.i + i.j != 9 || o.p () != 4)
    __builtin_abort ();
  P::Q q;
  if (q.q () != 7 + 3 * sizeof (int))
    __builtin_abort ();
}
