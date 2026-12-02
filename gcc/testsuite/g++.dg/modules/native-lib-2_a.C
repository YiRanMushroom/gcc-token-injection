// A module requires a native macro library that is not there when it is
// imported: the error names the module, the library and the directories
// searched.  _a is the library, _b the interface (finds it with
// -fnative-macro-path=.), after which it is deleted; _c imports.
// { dg-do link { target c++26 } }
// { dg-additional-options "-shared -fPIC" }
// { dg-final { file rename -force native-lib-2_a.exe libtinmods2.so } }

#include "../../../../contrib/token-injection/include/token_injection_native.h"

extern "C" tin_result
tin_two (const char *)
{
  tin_result r;
  r.ok = true;
  r.text = "2";
  return r;
}
