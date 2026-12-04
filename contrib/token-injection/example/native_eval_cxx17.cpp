// A native consteval function in plain C++17 (any compiler): TIN_WIRE and
// TIN_CONSTEVAL take the qualified name as parenthesized parts and give the
// same check values and the same entry as @wire_implementation and
// @native_consteval_implementation.  Called from native_eval.cpp.
#define TOKEN_INJECTION_RUNTIME
#include <gtl/native>
#include <cmath>
#include <string>
#include <vector>

namespace geo
{
  struct point
  {
    double x, y;
    TIN_WIRE ((geo, point), x, y)
  };
  struct shape
  {
    std::string name;
    std::vector<point> pts;
    TIN_WIRE ((geo, shape), name, pts)
  };

  double
  perimeter_impl (const shape &s)
  {
    double r = 0;
    for (std::size_t i = 0; i < s.pts.size (); ++i)
      {
	const point &p = s.pts[i], &q = s.pts[(i + 1) % s.pts.size ()];
	r += std::hypot (q.x - p.x, q.y - p.y);
      }
    return r;
  }
}

TIN_CONSTEVAL ((geo, perimeter), geo::perimeter_impl)
