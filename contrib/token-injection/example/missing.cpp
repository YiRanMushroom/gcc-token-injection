// Not part of the program: compiled by the test "missing_file", which
// expects the message of the native function as a compile error.
#include <meta>
#include "macros.h"

consteval
{
  std::meta::queue_injection (std::meta::native_call (^^embed_file,
						      ^^{ "no-such-file.glsl" }));
}
