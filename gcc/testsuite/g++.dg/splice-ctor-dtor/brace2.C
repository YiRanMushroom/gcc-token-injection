// X5: [:ctor:]{args} follows the rules of list-initialization.
// { dg-do compile }
// { dg-options "-std=c++26 -fsplice-ctor-dtor" }

#include <meta>
#include <initializer_list>
using namespace std::meta;

struct S
{
  int a;
  S (int a, int b = 0);
};
struct L
{
  L (std::initializer_list<int>);
};
struct T
{
  template <typename U> T (U, int);
};

consteval info
ctor (info cls)
{
  for (info m : members_of (cls, access_context::unchecked ()))
    if ((is_constructor (m) && is_user_provided (m))
	|| is_constructor_template (m))
      return m;
  return info ();
}

void
f (double d, long l)
{
  S a = [:ctor (^^S):]{2.5};		// { dg-error "narrowing conversion of .2.5e\\+0. from .double. to .int." }
  S b = [:ctor (^^S):]{1, d};		// { dg-warning "narrowing conversion of .d. from .double. to .int." }
  S c = [:ctor (^^S):]{l};		// { dg-warning "narrowing conversion of .l. from .long int. to .int." }
  S d1 = [:ctor (^^S):](2.5);		// OK, parentheses.
  S d2 = [:ctor (^^S):]{2};
  S d3 = [:ctor (^^S):]{2L};		// OK, a constant that fits.
  L e = [:ctor (^^L):]{1, 2.5};		// { dg-error "narrowing conversion of .2.5e\\+0. from .double. to .int." }
  L g = [:ctor (^^L):]{1, 2, 3};
  T h = [:ctor (^^T):]{'a', 2.5};	// { dg-error "narrowing conversion" }
  T i = template [:ctor (^^T):]<char>{'a', 2};
  S j = [:ctor (^^S):]{1, 2, 3};	// { dg-error "no matching function for call to .S::S\\(<brace-enclosed initializer list>\\)." }
  S k = [:ctor (^^S):]{};		// { dg-error "no matching function" }
  S m = [:ctor (^^S):]{.a = 1};		// { dg-error "designated initializers cannot be used with a non-aggregate type .S." }
  // { dg-error "no matching function" "" { target *-*-* } .-1 }
}

template <info R, typename U>
void
t (U u)
{
  // Not a constant: narrowing is a warning, as for S{u}.
  auto x = [:ctor (^^S):]{u};		// { dg-warning "narrowing conversion of .u. from .double. to .int." }
}

void
inst ()
{
  t<^^int> (1);
  t<^^int> (1.5);
}
