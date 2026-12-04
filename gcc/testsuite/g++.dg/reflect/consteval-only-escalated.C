// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// A call to an immediate-escalated function template that yields a
// consteval-only value is not allowed outside an immediate context.

#include <meta>

using std::meta::info;

template <class T> constexpr info t1 () { return ^^T; }
consteval info refl () { return ^^int; }
consteval bool use (info r) { return r == ^^int; }

void f () { (void) t1<int> (); }	// { dg-error "consteval-only|immediate" }
void g () { (void) refl (); }		// { dg-error "consteval-only|immediate" }

void
ok ()
{
  bool b = use (t1<int> ());
  constexpr info r = t1<long> ();
  (void) use (r);
  (void) b;
}

consteval void ok2 () { (void) t1<int> (); }
