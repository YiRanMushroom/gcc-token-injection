// The native source of native-source-1_a.C and _b.C (-fnative-source=):
// compiled and linked by the compiler, then found in its cache.
#include <gtl/native.h>
#include <string.h>

extern "C" tin_result
tin_src_answer (const char *text)
{
  tin_result r;
  r.ok = true;
  r.text = strcmp (text, "x") == 0 ? "42" : "43";
  return r;
}
