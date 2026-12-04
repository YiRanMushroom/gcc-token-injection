// TIN_WIRE with a one-part qualified name and two members, in native code
// compiled as C++17 with -pedantic-errors: no variadic macro argument list
// of <gtl/wire> is empty.
// { dg-do compile }
// { dg-options "-std=c++17 -pedantic-errors" }

#define TOKEN_INJECTION_RUNTIME
// The source copy, not the installed one: warnings in system headers are
// not reported.
#include "../../../../contrib/token-injection/include/gtl/wire"

struct T
{
  int a;
  double b;
  TIN_WIRE ((T), a, b)
};

struct U
{
  int a;
  TIN_WIRE ((U), a)
};

static_assert (gtl::native::wire::is_wire_v<T>, "");
static_assert (gtl::native::wire::is_wire_v<U>, "");
