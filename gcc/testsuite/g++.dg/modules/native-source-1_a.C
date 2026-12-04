// -fnative-source=: the compiler compiles native-source-1.cc with its own
// driver and links it into the native library of this translation unit, in
// the cache given with -fnative-cache=; _b finds both in the cache.
// (-nostdlib++: the build tree has no libstdc++ where the driver looks, and
// the source needs only the C library.)
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro -fnative-source=[srcdir]/native-source-1.cc -fnative-cache=native-source-cache -fnative-source-verbose -fnative-source-options=-nostdlib++" }

#include <meta>

extern "C" std::meta::native_result tin_src_answer (const char *);

consteval std::meta::token_sequence
answer (std::meta::token_sequence, std::meta::token_sequence args)
{
  return std::meta::native_call (^^tin_src_answer, args);
  // { dg-message "native source '\[^'\]*native-source-1.cc': compiling" "" { target *-*-* } .-1 }
  // { dg-message "native library '\[^'\]*': linking" "" { target *-*-* } .-2 }
}

constexpr int v = answer!(x);
static_assert (v == 42);
static_assert (answer!(y) == 43);
