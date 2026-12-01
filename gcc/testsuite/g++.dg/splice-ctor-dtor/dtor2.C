// X5: destructor splices in constant expressions end the lifetime, as
// x.~T() does.
// { dg-do compile }
// { dg-options "-std=c++26 -fsplice-ctor-dtor" }

#include <meta>
#include <memory>
using namespace std::meta;

struct S
{
  int *p;
  constexpr S (int *p) : p (p) {}
  constexpr ~S () { ++*p; }	// { dg-error "accessing .s. outside its lifetime" }
};
struct Triv { int i; };

constexpr int
f ()
{
  int n = 0;
  union U { S s; constexpr U (int *p) : s (p) {} constexpr ~U () {} } u (&n);
  u.s.[:^^S::~S:]();
  std::construct_at (&u.s, &n);
  S *q = &u.s;
  q->[:^^S::~S:]();
  return n;
}
static_assert (f () == 2);

constexpr int
g ()
{
  std::allocator<Triv> a;
  Triv *t = a.allocate (1);
  std::construct_at (t, 4);
  int r = t->i;
  t->[:^^Triv::~Triv:]();
  a.deallocate (t, 1);
  return r;
}
static_assert (g () == 4);

constexpr int
h ()
{
  int n = 0;
  {
    S s (&n);
    s.[:^^S::~S:]();
  }
  return n;
}
constexpr int hh = h ();	// { dg-message "in .constexpr. expansion" }
