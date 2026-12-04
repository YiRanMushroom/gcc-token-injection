// Not part of the program: compiled by the test "native_eval" with the
// libraries native_eval_lib (native_eval_native.cpp, built by this
// compiler with @wire_implementation and @native_consteval_implementation)
// and example_macros (native_eval_cxx17.cpp, plain C++17 with TIN_WIRE and
// TIN_CONSTEVAL).  It compiles iff every check holds.
#include <gtl/native_eval>
#include <string>
#include <tuple>
#include <vector>

namespace geo
{
  @wire struct point { double x, y; };
  @wire struct shape { std::string name; std::vector<point> pts; };

  // The native implementations of the same qualified names.
  @native_consteval consteval double area (const shape &);
  @native_consteval consteval shape scale (const shape &, double);
  // Another qualified name than its own.
  @native_consteval (geo::impl::fast_area)
  consteval double area_fast (const shape &);
  // Implemented with TIN_CONSTEVAL in a library built as C++17.
  @native_consteval consteval double perimeter (const shape &);
}

namespace bank
{
  // Its own to_wire / from_wire: @wire adds only wire_name and wire_check.
  @wire class money
  {
    long long cents_;

  public:
    constexpr explicit money (long long c) : cents_ (c) { }
    constexpr long long cents () const { return cents_; }
    constexpr std::tuple<long long> to_wire () const { return { cents_ }; }
    static constexpr money from_wire (long long c) { return money (c); }
  };
  @native_consteval consteval money with_interest (const money &, double);
}

consteval geo::shape
tri ()
{ return { "tri", { { 0, 0 }, { 4, 0 }, { 0, 3 } } }; }

static_assert (geo::area (tri ()) == 6.0);
static_assert (geo::area_fast (tri ()) == 6.0);
static_assert (geo::perimeter (tri ()) == 12.0);

// A wire value there and back.
consteval bool
scaled ()
{
  geo::shape s = geo::scale (tri (), 2.0);
  return s.name == "tri scaled" && s.pts.size () == 3 && s.pts[1].x == 8.0
	 && geo::area (s) == 24.0;
}
static_assert (scaled ());

static_assert (bank::with_interest (bank::money (10000), 0.05).cents ()
	       == 10500);
