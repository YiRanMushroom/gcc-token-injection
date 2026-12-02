// Deferred class completion: a pending class is open: std::meta::is_open
// is true for it, and add_base from a consteval block after its closing
// brace adds a direct base (its member function bodies, parsed at
// completion, see the base's members).  Once complete, add_base is an
// error with a note where it was required to be complete.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
using namespace std::meta;

struct Base { int b = 40; int get_b () const { return b; } };

struct S {
  int s = 2;
  int sum () const { return s + get_b (); }	// GET_B: from the base added below
};

static_assert (is_open (^^S));
consteval { add_base (^^S, ^^Base); }
consteval { queue_injection (^^S, ^^{ int extra = 100; }); }

static_assert (bases_of (^^S, access_context::unchecked ()).size () == 1);	// completes S
static_assert (!is_open (^^S));

int
main ()
{
  S x;
  const Base &rb = x;
  if (x.sum () != 42 || rb.b != 40 || x.extra != 100)
    __builtin_abort ();
}
