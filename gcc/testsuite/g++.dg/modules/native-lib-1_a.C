// A module that needs a native macro library: this file is the library
// (libtinmods1.so); _b is the module interface, which requires it by name
// with std::meta::require_native_library; _c imports the module and gets
// the library loaded from the directory of the CMI, with -MD listing it;
// _d checks that a native result cannot carry an import-declaration.
// { dg-do link { target c++26 } }
// { dg-additional-options "-shared -fPIC" }
// { dg-final { file rename -force native-lib-1_a.exe libtinmods1.so } }

#include "../../../../contrib/token-injection/include/token_injection_native.h"
#include <string.h>

extern "C" tin_result
tin_answer (const char *text)
{
  tin_result r;
  r.ok = true;
  r.text = strcmp (text, "x") == 0 ? "42" : "43";
  return r;
}

extern "C" tin_result
tin_bad_import (const char *)
{
  tin_result r;
  r.ok = true;
  r.text = "import other; constexpr int after_import = 1;";
  return r;
}
