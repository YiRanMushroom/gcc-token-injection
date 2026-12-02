// Deferred class completion: the bodies of member functions are parsed
// when the class is completed, so they see the declarations made before
// that point (here the first use of the class), not only those before its
// closing brace.  lazy-complete-noflag.C is the same program without
// -ftoken-injection.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

int h (long) { return 0; }

struct C {
  int f () const { return h (0); }
};

int h (int) { return 1; }

int
main ()
{
  C c;					// completes C: h (int) is visible
  if (c.f () != 1)
    __builtin_abort ();
}
