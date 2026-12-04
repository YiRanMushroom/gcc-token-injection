// -fnative-source=: a native source that does not compile is an error of
// this translation unit, at the first native_call, with the native
// compiler's diagnostics.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro -fnative-source=[srcdir]/native-source-2.cc -fnative-cache=native-source-cache-2" }
// { dg-final { file delete -force native-source-cache-2 } }

#include <meta>

extern "C" std::meta::native_result tin_src_broken (const char *);

consteval std::meta::token_sequence
broken (std::meta::token_sequence, std::meta::token_sequence args)
{
  return std::meta::native_call (^^tin_src_broken, args);
  // { dg-error "the native source '\[^'\]*native-source-2.cc' does not compile" "" { target *-*-* } .-1 }
  // { dg-message "the native compiler said:.*no_such_function_in_native_source" "" { target *-*-* } .-2 }
}

constexpr int v = broken!(x);
