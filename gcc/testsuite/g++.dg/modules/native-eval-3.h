// The types of native-eval-3_a.C and _b.C, included by both sides.
#include <gtl/native_eval>
#include <tuple>

namespace geo
{
  template <class T> struct vec { T x, y; };
}

// Every geo::vec<T> is a wire type (the element types tell them apart).
template <class T>
struct gtl::wire<geo::vec<T>>
{
  static constexpr const char *wire_name = "geo::vec";
  static constexpr std::tuple<T, T>
  to_wire (const geo::vec<T> &v)
  { return std::tuple<T, T> (v.x, v.y); }
  static constexpr geo::vec<T>
  from_wire (T x, T y)
  { return geo::vec<T> { x, y }; }
};
