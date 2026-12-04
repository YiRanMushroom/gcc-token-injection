// <gtl/native.h> is installed with the compiler: found with no -I.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }

#include <gtl/native.h>

static_assert (sizeof (tin_seq) == sizeof (uint32_t));
