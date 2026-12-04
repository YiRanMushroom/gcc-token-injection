// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }

#include <meta>

template <std::meta::info R> void f () { namespace A = [:R:]; }	// { dg-error "expected a reflection of a namespace" }
template void f<^^int> ();
template <std::meta::info R> void g () { namespace A = [:R:]; }	// { dg-error "global namespace|namespace" }
template void g<^^::> ();
