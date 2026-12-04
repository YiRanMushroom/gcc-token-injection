// @wire generates both directions on either side, so a class that declares
// only one of to_wire / from_wire is an error: both or neither.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fmetaclass -ftoken-reflections" }

#include <gtl/native_eval>
#include <tuple>

namespace geo
{
  @wire struct only_to // { dg-error "geo::only_to declares to_wire but not from_wire; declare both or neither" }
  {
    int v;
    constexpr std::tuple<int> to_wire () const { return { v }; }
  };

  @wire struct only_from // { dg-error "geo::only_from declares from_wire but not to_wire" }
  {
    int v;
    static constexpr only_from from_wire (int v) { return { v }; }
  };

  @wire struct both { int v; };
}
