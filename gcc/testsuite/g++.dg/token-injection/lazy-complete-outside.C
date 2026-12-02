// Deferred class completion: a class is not completed at its closing brace;
// until its first use that needs it complete, a consteval block after the
// class may add members to it with queue_injection (^^C, seq), including
// data members and virtual functions.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

struct C {
  int a = 1;
  int get () const { return a + extra; }   // EXTRA: added below
};

C *make ();                                 // no completion needed

consteval { std::meta::queue_injection (^^C, ^^{ int extra = 7; }); }
consteval {
  std::meta::queue_injection (^^C, ^^{
    virtual int f () const { return 10 * a; }
    virtual ~C () = default;
  });
}

struct D : C { int f () const override { return 100; } };   // completes C

static_assert (sizeof (C) > 2 * sizeof (int));
static_assert (std::is_polymorphic_v<C>);

int
main ()
{
  C c;
  if (c.extra != 7 || c.get () != 8 || c.f () != 10
      || (char *) &c.extra <= (char *) &c.a)
    __builtin_abort ();
  D d;
  const C &r = d;
  if (r.f () != 100)
    __builtin_abort ();
}
