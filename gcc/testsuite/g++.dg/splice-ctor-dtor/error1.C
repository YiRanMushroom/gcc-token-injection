// X5: what a constructor or destructor splice cannot be used for.
// { dg-do compile }
// { dg-options "-std=c++26 -fsplice-ctor-dtor" }

#include <meta>
using namespace std::meta;

struct S
{
  S (int);
  template <typename T> S (T, T);
  ~S ();
  void f ();
};
struct D : S { D (); ~D (); };
struct O { ~O (); };
struct Abs { Abs (); virtual void f () = 0; };

consteval info
first (info cls, bool (*pred) (info))
{
  for (info m : members_of (cls, access_context::unchecked ()))
    if (pred (m))
      return m;
  return info ();
}
constexpr info ctor = first (^^S, [] (info m) { return is_constructor (m) && !is_template (m) && is_user_provided (m); });
constexpr info ctmpl = first (^^S, is_constructor_template);
constexpr info dtor = ^^S::~S;
constexpr info actor = first (^^Abs, [] (info m) { return is_constructor (m) && is_user_provided (m); });

void
g (S &s, S *p, D &d, O &o, int i)
{
  [:ctor:];			// { dg-error "splice of constructor .S::S\\(int\\). must be followed by an argument list" }
  auto a = [:ctor:];		// { dg-error "must be followed by an argument list" }
  auto b = &[:ctor:];		// { dg-error "cannot take the address of constructor" }
  auto c = ([:ctor:]) (1);	// { dg-error "must be followed by an argument list" }
  template [:ctmpl:]<int>;	// { dg-error "must be followed by an argument list" }
  s.[:ctor:](1);		// { dg-error "cannot use constructor .S::S\\(int\\). in a class member access" }
  p->[:ctor:](1);		// { dg-error "cannot use constructor" }

  [:dtor:]();			// { dg-error "splice of destructor .S::~S\\(\\). must be the member name of a class member access call" }
  [:dtor:];			// { dg-error "must be the member name of a class member access call" }
  auto e = &[:dtor:];		// { dg-error "must be the member name of a class member access call" }
  s.[:dtor:];			// { dg-error "splice of destructor .S::~S\\(\\). must be followed by .\\(\\)." }
  auto h = &(p->[:dtor:]);	// { dg-error "must be followed by .\\(\\)." }

  // Wrong class.
  o.[:dtor:]();			// { dg-error ".S::~S\\(\\). is not a member of .O." }
  s.[:^^D::~D:]();		// { dg-error ".D::~D\\(\\). is not a member of .S." }
  i.[:dtor:]();			// { dg-error "request for member .S::~S\\(\\). in .i., which is of non-class type .int." }
  d.[:dtor:]();			// OK, base class.

  // The usual rules of a call still apply.
  s.[:dtor:](1);		// { dg-error "no matching function" }
  S x = [:ctor:]();		// { dg-error "no matching function" }
  S y = [:ctor:](1, 2);		// { dg-error "no matching function" }
  S z = [:ctor:]("");		// { dg-error "invalid conversion from .const char\\*. to .int." }
  S w = [:ctmpl:](1, 2.0);	// { dg-error "no matching function" }
  auto v = [:actor:]();		// { dg-error "abstract" }
}

template <info R>
void
t1 ()
{
  [:R:];			// { dg-error "must be followed by an argument list" }
}
template <info R>
void
t2 (S *p)
{
  [:R:]();			// { dg-error "must be the member name of a class member access call" }
}
template <info R>
void
t3 (S *p)
{
  p->[:R:];			// { dg-error "must be followed by .\\(\\)." }
}
template <info R>
void
t4 (O *p)
{
  p->[:R:]();			// { dg-error ".S::~S\\(\\). is not a member of .O." }
}

void
inst (S *p, O *o)
{
  t1<ctor> ();
  t2<dtor> (p);
  t3<dtor> (p);
  t4<dtor> (o);
}
