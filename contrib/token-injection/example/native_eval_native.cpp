// The native implementations of native_eval.cpp, built by this compiler
// (-fnative-source=, which defines TOKEN_INJECTION_RUNTIME, or as the
// prebuilt library native_eval_lib): the same qualified names, the wire
// types of the shared header geo.hpp.
#ifndef TOKEN_INJECTION_RUNTIME
#define TOKEN_INJECTION_RUNTIME
#endif
#include "geo.hpp"
#include <cmath>

namespace geo
{
  @native_consteval_implementation double
  area (const shape &s)
  {
    double a = 0;
    for (std::size_t i = 0; i < s.pts.size (); ++i)
      {
	const point &p = s.pts[i], &q = s.pts[(i + 1) % s.pts.size ()];
	a += p.x * q.y - q.x * p.y;
      }
    return std::fabs (a) / 2;
  }

  @native_consteval_implementation shape
  scale (const shape &s, double k)
  {
    shape out { s.name + " scaled", {} };
    for (const point &p : s.pts)
      out.pts.push_back ({ p.x * k, p.y * k });
    return out;
  }

  namespace impl
  {
    @native_consteval_implementation double
    fast_area (const shape &s)
    { return geo::area (s); }
  }
}

namespace bank
{
  @native_consteval_implementation money
  with_interest (const money &m, double rate)
  { return money (std::llround (m.cents () * (1 + rate))); }
}
