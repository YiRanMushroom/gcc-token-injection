// X4: a library that cannot be loaded is reported at the first call
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fnative-macro-lib=/nonexistent/libx4-no-such.so" }

#include <meta>

std::meta::native_result f (const char *);

constexpr auto t = std::meta::native_call (^^f, ^^{ a b });
// { dg-error "cannot load native macro library: \[^\n\]*libx4-no-such.so" "" { target *-*-* } .-1 }
// { dg-error "\\(symbol '_Z1fPKc'\\) is not defined in a library" "" { target *-*-* } .-2 }
