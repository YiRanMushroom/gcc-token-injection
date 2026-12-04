// <gtl/map> is installed with the compiler: found with no -I.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }

#include <meta>
#include <gtl/map>

consteval int
f ()
{
  gtl::map<int, int> m { { 3, 30 }, { 1, 10 } };
  m[2] = 20;
  int prev = 0, sum = 0;
  for (auto [k, v] : m)
    {
      if (k <= prev)
	return -1;
      prev = k;
      sum += v;
    }
  return sum + m.lower_bound (2)->second;
}
static_assert (f () == 80);
