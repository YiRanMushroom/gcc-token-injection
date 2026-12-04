// -fnative-source=: the same source and options as _a, so the object and
// the library are found in the cache, nothing is compiled.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro -fnative-source=[srcdir]/native-source-1.cc -fnative-cache=native-source-cache -fnative-source-verbose -fnative-source-options=-nostdlib++" }
// { dg-final { file delete -force native-source-cache } }

#include <meta>

extern "C" std::meta::native_result tin_src_answer (const char *);

consteval std::meta::token_sequence
answer (std::meta::token_sequence, std::meta::token_sequence args)
{
  return std::meta::native_call (^^tin_src_answer, args);
  // { dg-message "native source '\[^'\]*native-source-1.cc': found in the cache" "" { target *-*-* } .-1 }
  // { dg-message "native library '\[^'\]*': found in the cache" "" { target *-*-* } .-2 }
}

constexpr int v = answer!(x);
static_assert (v == 42);
