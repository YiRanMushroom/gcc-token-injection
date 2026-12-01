// X5: without -fsplice-ctor-dtor nothing changes.
// { dg-do compile }
// { dg-options "-std=c++26 -freflection" }

#include <meta>
using namespace std::meta;

struct S
{
  S (int);
  ~S ();
};

consteval info
ctor (info cls)
{
  for (info m : members_of (cls, access_context::unchecked ()))
    if (is_constructor (m) && is_user_provided (m))
      return m;
  return info ();
}

void
g (S *p)
{
  S x = [:ctor (^^S):](1);	// { dg-error "cannot use constructor or destructor .S::S\\(int\\). in a splice expression" }
  [:ctor (^^S):];		// { dg-error "cannot use constructor or destructor" }
  p->[:^^S::~S:]();		// { dg-error "cannot use constructor or destructor .S::~S\\(\\). in a splice expression" }
  [:^^S::~S:]();		// { dg-error "cannot use constructor or destructor" }
}

template <info R>
void
t (S *p)
{
  p->[:R:]();			// { dg-error "cannot use constructor or destructor" }
}
template <info R>
auto
u ()
{
  return [:R:](1);		// { dg-error "cannot use constructor or destructor" }
}

void
inst (S *p)
{
  t<^^S::~S> (p);
  u<ctor (^^S)> ();
}
