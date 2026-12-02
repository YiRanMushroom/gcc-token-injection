// Deferred class completion: friend declarations may be added to a
// complete class from a consteval block, to a plain class and to a class
// template specialization; a hidden friend defined there is found by
// argument-dependent lookup from then on.  Friend classes too.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <cstddef>

using std::meta::queue_injection;

struct C { int v = 4; };
C c0;					// completes C

consteval {
  queue_injection (^^C, ^^{
    friend std::size_t hash (const C &c) { return c.v * 3; }
    friend struct Peeker;
  });
}

template <class T> struct X { T t; };
X<int> x0 { 5 };			// instantiates X<int>

consteval {
  queue_injection (^^X<int>, ^^{
    friend std::size_t hash (const X<int> &x) { return x.t + 100; }
  });
}

class P { int secret = 9; };
P p0;
consteval { queue_injection (^^P, ^^{ friend struct Peeker; }); }
struct Peeker { static int peek (const P &p) { return p.secret; } };

int
main ()
{
  if (hash (c0) != 12 || hash (x0) != 105 || Peeker::peek (p0) != 9)
    __builtin_abort ();
}
