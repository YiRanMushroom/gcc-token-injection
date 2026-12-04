// <gtl/native> is installed with the compiler: found with no -I.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }

#include <gtl/native>

gtl::native::token_sequence *p = nullptr;
