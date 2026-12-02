// X5: errors of new [:ctor:].
// { dg-do compile }
// { dg-options "-std=c++26 -fsplice-ctor-dtor" }

#include <meta>
using namespace std::meta;

struct S
{
  S (int, int);
  template <typename U> S (U);
};

consteval info
ctor (info cls)
{
  for (info m : members_of (cls, access_context::unchecked ()))
    if (is_constructor (m) && !is_template (m) && parameters_of (m).size () == 2)
      return m;
  return info ();
}
consteval info
ctor_template (info cls)
{
  for (info m : members_of (cls, access_context::unchecked ()))
    if (is_constructor_template (m))
      return m;
  return info ();
}

constexpr info c = ctor (^^S);
constexpr info t = ctor_template (^^S);

void
f (int n)
{
  new [:c:][3];		// { dg-error "a constructor splice cannot be used in an array new-expression" }
  new [:c:][n]{1, 2};	// { dg-error "a constructor splice cannot be used in an array new-expression" }
  new [:t:](1);		// { dg-error "needs template arguments" }
  new [:c:];		// { dg-error "must be followed by an argument list" }
  new [:c:]("x", 1);	// { dg-error "invalid conversion|no matching" }
  new [:t:]<int>(1);	// OK
}

template <info C> auto *arr () { return new [:C:][2]; } // { dg-error "a constructor splice cannot be used in an array new-expression" }
auto *a = arr<c> ();
