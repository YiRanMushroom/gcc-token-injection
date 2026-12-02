// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fnative-macro-path=." }
// { dg-final { file delete libtinmods2.so } }

module;
#include <meta>
export module natmod2;
// { dg-module-cmi natmod2 }

consteval { std::meta::require_native_library ("tinmods2"); }
export extern "C" std::meta::native_result tin_two (const char *);
static_assert (std::meta::native_call (^^tin_two, ^^{ }).size () == 1);
