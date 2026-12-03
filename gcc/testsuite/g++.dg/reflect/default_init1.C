// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// [dcl.init.general]: default-initializing a std::meta::info object
// zero-initializes it to the null reflection, also with automatic and
// dynamic storage duration.

#include <meta>

using info = std::meta::info;

consteval bool
local ()
{
  info l;
  const info c;
  info a[3];
  info m[2][2];
  return (l == info () && c == info () && a[0] == info () && a[2] == info ()
	  && m[1][1] == info ());
}
static_assert (local ());

consteval bool
assigned ()
{
  info l;
  l = ^^int;
  return l == ^^int;
}
static_assert (assigned ());

consteval bool
dynamic ()
{
  info *p = new info;
  info *q = new info[3];
  const info *c = new const info;
  int n = 2;
  info (*m)[2] = new info[n][2];
  bool ok = (*p == info () && q[0] == info () && q[2] == info ()
	     && *c == info () && m[1][1] == info ());
  delete p;
  delete[] q;
  delete c;
  delete[] m;
  return ok;
}
static_assert (dynamic ());

template <class T>
consteval bool
dependent ()
{
  T l;
  T *p = new T;
  T *q = new T[2];
  bool ok = l == T () && *p == T () && q[1] == T ();
  delete p;
  delete[] q;
  return ok;
}
static_assert (dependent <info> ());

template <class>
consteval bool
in_template ()
{
  info *p = new info;
  bool ok = *p == info ();
  delete p;
  return ok;
}
static_assert (in_template <int> ());

// Members: the implicit default constructor (trivial or not) and a
// constructor without a mem-initializer default-initialize them.
struct S { info r; info a[2]; };
struct U { info r; int i; constexpr U () { } };
struct V { info r; S s; V () = default; constexpr ~V () { } };

consteval bool
members ()
{
  S s;
  U u;
  V v;
  S *p = new S;
  S *q = new S[2];
  bool ok = (s.r == info () && s.a[1] == info () && u.r == info ()
	     && v.r == info () && v.s.a[0] == info () && p->r == info ()
	     && q[1].a[1] == info ());
  delete p;
  delete[] q;
  return ok;
}
static_assert (members ());

// Only the std::meta::info subobjects are initialized.
struct W { info r; int i; };
consteval int
partial ()
{
  W w;
  return w.i;	// { dg-error "uninitialized" }
}
constexpr int i = partial ();	// { dg-message "in .constexpr. expansion" }
