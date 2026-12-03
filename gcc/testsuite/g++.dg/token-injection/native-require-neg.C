// std::meta::require_native_library: a library that is not found, a path
// instead of a name.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fnative-macro-path=/nonexistent/tin-a -fnative-macro-path=/nonexistent/tin-b" }

#include <meta>

consteval { std::meta::require_native_library ("tin_no_such_lib"); } // { dg-error "native macro library 'tin_no_such_lib' \\('libtin_no_such_lib.so'\\) not found" }
// { dg-message "searched: /nonexistent/tin-a, /nonexistent/tin-b" "" { target *-*-* } .-1 }
consteval { std::meta::require_native_library ("dir/libx.so"); } // { dg-error "'dir/libx.so' is not a library name" }
consteval { std::meta::require_native_library (""); } // { dg-error "'' is not a library name" }
