// { dg-do run { target c++20 } }
// { dg-options "-std=gnu++20" }
// The class prvalue result of a statement-expression is destroyed once,
// both in constant evaluation and at run time.

struct D { int *p; constexpr ~D () { ++*p; } };
struct R { int x; int *p; constexpr ~R () { *p += 100; } };

constexpr int
t4 ()
{
  int n = 0;
  int v = ({ D d{&n}; R{n + 1, &n}; }).x;
  return n * 10 + v;
}
static_assert (t4 () == 1011);

constexpr int c1 (bool b) { int n = 0; { R r = b ? R{1, &n} : R{2, &n}; } return n; }
static_assert (c1 (true) == 100);
constexpr int c2 () { int n = 0; int v = (true ? R{1, &n} : R{2, &n}).x; return n + v; }
static_assert (c2 () == 101);
constexpr int c3 () { int n = 0; { R r = ({ R{1, &n}; }); } return n; }
static_assert (c3 () == 100);
constexpr int c4 () { int n = 0; R r = ({ R{1, &n}; }); return n; }
static_assert (c4 () == 0);

int
main ()
{
  if (t4 () != 1011 || c1 (false) != 100 || c2 () != 101 || c3 () != 100
      || c4 () != 0)
    __builtin_abort ();
}
