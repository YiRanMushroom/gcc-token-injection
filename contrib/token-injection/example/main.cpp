#include <meta>
#include <cstdio>
#include "macros.h"

// The file is read while compiling; SHADER_PATH comes from CMake.
// embed_file returns one string literal token.
consteval
{
  auto text = std::meta::native_call (^^embed_file, ^^{ SHADER_PATH });
  std::meta::queue_injection (^^{ constexpr char shader[] = \(text); });
}

struct Point
{
  int x, y, z;
  consteval
  {
    std::meta::queue_injection (std::meta::native_call (^^make_getters,
							^^{ x y z }));
  }
};

// The structured interface.  Inner is not visible by its name inside
// Shape; the accessors name it through entity tokens.
namespace geo { struct Inner { int a; }; }

struct Shape
{
  geo::Inner in;
  float w;
  consteval
  {
    std::meta::queue_injection (std::meta::native_call (^^make_accessors,
							^^{ \(^^Shape) }));
  }
};

// Version 2: read_text reads the file and makes it a dependency of this
// translation unit (it appears in the -MD output, so CMake recompiles
// main.cpp when it changes, without an OBJECT_DEPENDS).
consteval
{
  auto text = std::meta::native_call (^^read_text, ^^{ SHADER_PATH });
  std::meta::queue_injection (^^{ constexpr char shader_again[] = \(text); });
}

// What make_accessors returned, as text.
constexpr const char *shape_accessors
  = std::define_static_string (std::meta::display_string_of (
      std::meta::native_call (^^make_accessors, ^^{ \(^^Shape) })));

// The typed C++ layer.
struct Sample
{
  int id;
  double weight;
  consteval
  {
    std::meta::queue_injection (std::meta::native_call (^^describe_fields,
							^^{ \(^^Sample) }));
  }
};

int
main ()
{
  Point p {1, 2, 3};
  std::printf ("%s", shader);
  std::printf ("point: %d %d %d\n", p.get_x (), p.get_y (), p.get_z ());

  Shape s {{7}, 1.5f};
  s.set_w (2.5f);
  s.set_in (geo::Inner {8});
  std::printf ("shape: %d %g\n", s.get_in ().a, s.get_w ());
  std::printf ("accessors: %s\n", shape_accessors);

  Sample sm {4, 0.5};
  std::printf ("fields (%d):", Sample::field_count);
  sm.for_each_field ([] (const char *name, auto v) {
    std::printf (" %s=%g", name, (double) v);
  });
  std::printf ("\n");

  // CTest's PASS_REGULAR_EXPRESSION is not strict across lines: check here.
  return !(s.get_in ().a == 8 && s.get_w () == 2.5f
	   && std::string_view (shader) == shader_again
	   && Sample::field_count == 2
	   && Sample::field_names[0][0] == 'i'
	   && Sample::field_names[1][0] == 'w');
}
