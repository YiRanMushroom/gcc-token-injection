// The types of native-eval-2_a.C and _b.C, included by both sides: a
// third-party-like aggregate wired with gtl::implement_wire<T>!(), and a
// class with private members wired by a hand-written gtl::wire<T>.
#include <gtl/native_eval>
#include <optional>
#include <tuple>
#include <utility>

namespace third
{
  struct rect { int w, h; };

  class temp
  {
    double k_;

  public:
    constexpr explicit temp (double k) : k_ (k) { }
    constexpr double kelvin () const { return k_; }
  };
}

gtl::implement_wire<third::rect>!();

template <>
struct gtl::wire<third::temp>
{
  static constexpr const char *wire_name = "third::temp";
  static constexpr std::tuple<double>
  to_wire (const third::temp &t)
  { return std::tuple<double> (t.kelvin ()); }
  static constexpr third::temp
  from_wire (double k)
  { return third::temp (k); }
};
