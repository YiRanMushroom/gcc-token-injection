// Linkage of added member functions: an added member function with
// internal linkage can be named by a pointer to member in a constant
// expression and as a template argument; lambdas and static locals in it
// work; an explicit instantiation of a class template specialization with
// added members instantiates them.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

struct S {
  int x = 2;
  consteval {
    std::meta::queue_injection (^^{
      int f () const { return x; }
      int with_lambda () const { auto l = [this] { return x * 10; }; return l (); }
      int count () const { static int n; return ++n; }
    });
  }
};

constexpr int (S::*pf) () const = &S::f;

template <int (S::*P) () const>
int
call (const S &s)
{
  return (s.*P) ();
}

template <class T>
struct Box {
  T v;
  consteval { std::meta::queue_injection (^^{ T twice () const { return v + v; } }); }
};

template struct Box<int>;

int
main ()
{
  S s;
  if ((s.*pf) () != 2 || call<&S::f> (s) != 2 || s.with_lambda () != 20)
    __builtin_abort ();
  if (s.count () != 1 || s.count () != 2)
    __builtin_abort ();
  Box<int> b { 4 };
  if (b.twice () != 8)
    __builtin_abort ();
}
