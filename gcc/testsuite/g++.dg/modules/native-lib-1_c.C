// { dg-do compile { target c++26 } }
// Neither -fnative-macro-lib= nor -fnative-macro-path= nor -fnative-call:
// importing the module loads the library from the directory of its CMI.
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -MD" }

#include <meta>
import natmod;

static_assert (in_module == 42);
static_assert (answer!(x) == 42);
static_assert (answer!(y) == 43);

// { dg-final { scan-file native-lib-1_c.d "gcm.cache/libtinmods1.so" } }
// { dg-final { file delete native-lib-1_c.d } }
