// The native implementations of native_eval.cpp, built by this compiler:
// the same qualified names, declared with the native-side decorators.
#define TOKEN_INJECTION_RUNTIME
#include <gtl/native_eval>
#include <cmath>
#include <string>
#include <tuple>
#include <vector>

namespace geo
{
  @wire_implementation struct point { double x, y; };
  @wire_implementation struct shape { std::string name; std::vector<point> pts; };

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
  @wire_implementation class money
  {
    long long cents_;

  public:
    explicit money (long long c) : cents_ (c) { }
    long long cents () const { return cents_; }
    std::tuple<long long> to_wire () const { return { cents_ }; }
    static money from_wire (long long c) { return money (c); }
  };

  @native_consteval_implementation money
  with_interest (const money &m, double rate)
  { return money (std::llround (m.cents () * (1 + rate))); }
}
