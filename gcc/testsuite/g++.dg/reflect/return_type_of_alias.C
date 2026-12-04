// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// return_type_of gives the underlying type, like type_of: a typedef-name
// does not introduce a new type ([dcl.typedef]).

#include <meta>

using I = int;
I g ();
I v;
using F = I (long);
template <class T> using Id = T;
Id<const I> *h ();

static_assert (std::meta::return_type_of (^^g) == ^^int);
static_assert (std::meta::return_type_of (^^F) == ^^int);
static_assert (std::meta::return_type_of (^^I ()) == ^^int);
static_assert (std::meta::return_type_of (^^h) == ^^const int *);
static_assert (std::meta::type_of (^^v) == ^^int);
static_assert (std::meta::return_type_of (^^g) == std::meta::type_of (^^v));
