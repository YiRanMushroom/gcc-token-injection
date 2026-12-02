// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fnative-macro-path=." }
// After this file the library moves next to the CMI, where _c finds it.
// { dg-final { file rename -force libtinmods1.so gcm.cache/libtinmods1.so } }

module;
#include <meta>
export module natmod;
// { dg-module-cmi natmod }

consteval { std::meta::require_native_library ("tinmods1"); }
// Once per compilation: a second requirement does nothing.
consteval { std::meta::require_native_library ("tinmods1"); }

export extern "C" std::meta::native_result tin_answer (const char *);
export extern "C" std::meta::native_result tin_bad_import (const char *);
export consteval std::meta::token_sequence
answer (std::meta::token_sequence, std::meta::token_sequence args)
{
  return std::meta::native_call (^^tin_answer, args);
}

// The module itself uses the library.
export constexpr int in_module = answer!(x);
static_assert (in_module == 42);
