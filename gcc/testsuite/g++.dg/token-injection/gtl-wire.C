// <gtl/wire> is installed with the compiler: found with no -I.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }

#include <meta>
#include <type_traits>
#include <gtl/wire>

static_assert (std::is_same_v<gtl::native::wire::info, std::meta::info>);
