// X5: errors of new [:ctor:].
// { dg-do compile }
// { dg-options "-std=c++26 -fsplice-ctor-dtor" }

#include <meta>
using namespace std::meta;

struct S
{
  S ();
  S (int, int);
  template <typename U> S (U);
};
struct E { E (int = 1, int = 2); };

consteval info
ctor (info cls, std::size_t n)
{
  for (info m : members_of (cls, access_context::unchecked ()))
    if (is_constructor (m) && !is_template (m) && parameters_of (m).size () == n)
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

constexpr info c0 = ctor (^^S, 0);
constexpr info c = ctor (^^S, 2);
constexpr info e = ctor (^^E, 2);
constexpr info t = ctor_template (^^S);

void
f (int n)
{
  new [:c:][3];		// { dg-error "must name a constructor without parameters" }
  new [:e:][n];		// { dg-error "must name a constructor without parameters" }
  new [:c0:][n]{};	// { dg-error "array new-expression cannot have an initializer" }
  new [:c0:][n]();	// { dg-error "array new-expression cannot have an initializer" }
  new [:c0:][n];	// OK
  new [:t:](1);		// { dg-error "needs template arguments" }
  new [:c:];		// { dg-error "must be followed by an argument list" }
  new [:c:]("x", 1);	// { dg-error "invalid conversion|no matching" }
  new [:t:]<int>(1);	// OK
}

template <info C> auto *arr () { return new [:C:][2]; } // { dg-error "must name a constructor without parameters" }
auto *a = arr<c> ();
