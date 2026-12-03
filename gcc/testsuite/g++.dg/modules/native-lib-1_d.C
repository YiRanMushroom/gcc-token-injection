// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro" }
// The text a native function returns is injected tokens too: it cannot
// contain an import-declaration.
// { dg-final { file delete gcm.cache/libtinmods1.so } }

#include <meta>
import natmod;

consteval {
  std::meta::queue_injection (std::meta::native_call (^^tin_bad_import, ^^{ })); // { dg-error "an import-declaration cannot come from injected tokens" }
  // { dg-message "the tokens are injected here" "" { target *-*-* } .-1 }
}
static_assert (after_import == 1);
