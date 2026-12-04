// The native source of native-source-2.C: it does not compile.
#include <gtl/native.h>

extern "C" tin_result
tin_src_broken (const char *)
{
  return no_such_function_in_native_source ();
}
