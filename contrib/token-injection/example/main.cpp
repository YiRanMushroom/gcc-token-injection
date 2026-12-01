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

int
main ()
{
  Point p {1, 2, 3};
  std::printf ("%s", shader);
  std::printf ("point: %d %d %d\n", p.get_x (), p.get_y (), p.get_z ());
}
