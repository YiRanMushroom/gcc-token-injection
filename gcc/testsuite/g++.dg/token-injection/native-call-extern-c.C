// X4: a native function declared extern "C" is looked up by its plain
// name, another one by its mangled name (user decision 2026-12-02).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fnative-macro-lib=/nonexistent/libx4-no-such.so" }

#include <meta>

extern "C" std::meta::native_result c_fn (const char *);
namespace n { std::meta::native_result cxx_fn (const char *); }

constexpr auto t1 = std::meta::native_call (^^c_fn, ^^{ a b });
// { dg-error "cannot load native macro library" "" { target *-*-* } .-1 }
// { dg-error "\\(symbol 'c_fn'\\) is not defined in a library" "" { target *-*-* } .-2 }
constexpr auto t2 = std::meta::native_call (^^n::cxx_fn, ^^{ a b });
// { dg-error "\\(symbol '_ZN1n6cxx_fnEPKc'\\) is not defined in a library" "" { target *-*-* } .-1 }
