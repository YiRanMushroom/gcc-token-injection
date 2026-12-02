// A use of a member after std::meta::remove removed it is diagnosed where it happens, with a note where it was removed: splicing a reflection formed before (in an NSDMI, a member function body, at namespace scope, also of a static data member, a member function and a nested class), an entity token in an injected token sequence naming it; a member function body or an NSDMI parsed at the closing brace that names it gets the ordinary lookup error, with a note about the removal.  Nothing is checked at the time of the removal.
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-injection" }
// { dg-prune-output "in token sequence injected here" }

#include <meta>

using namespace std::meta;

struct C
{
  int p;
  static int sp;
  void f ();
  struct N { };
  static constexpr info rp = ^^p;
  static constexpr info rsp = ^^sp;
  static constexpr info rf = ^^f;
  static constexpr info rn = ^^N;
  consteval {
    remove (^^C::p);  // { dg-message "removed here" }
    remove (^^C::sp);  // { dg-message "removed here" }
    remove (^^C::f);  // { dg-message "removed here" }
    remove (^^C::N);  // { dg-message "removed here" }
  }
  int q = [: rp :];  // { dg-error "'C::p' was removed from 'C'" }
  void h ()
  {
    (void) this->[: rp :];  // { dg-error "'C::p' was removed from 'C'" }
    (void) [: rsp :];  // { dg-error "'C::sp' was removed from 'C'" }
    [: rf :] ();  // { dg-error "'void C::f\\(\\)' was removed from 'C'" }
  }
};

struct D
{
  int m;
  int n;
  static constexpr info rm = ^^m;
  consteval { remove (^^D::m); }  // { dg-message "removed here" }
  consteval { queue_injection (^^{ int k = \(rm); }); }  // { dg-error "'D::m' was removed from 'D'" }
};

struct E
{
  struct In { };
  static constexpr info ri = ^^In;
  consteval { remove (^^E::In); }  // { dg-message "removed here" }
  consteval { queue_injection (^^{ \(ri) *p; }); }  // { dg-error "'struct E::In' was removed from 'E'" }
};

struct F
{
  int a;
  int b;
  int c = b;  // { dg-error "'b' was not declared in this scope" }
  int use () { return a; }  // { dg-error "'a' was not declared in this scope" }
  int qual () { return F::a + this->a; }  // { dg-error "'a' is not a member of 'F'" }
  // { dg-error "'struct F' has no member named 'a'" "" { target *-*-* } .-1 }
  consteval {
    remove (^^F::a);  // { dg-message "'F::a' was removed from 'F' here" }
    remove (^^F::b);  // { dg-message "'F::b' was removed from 'F' here" }
  }
};

constexpr info rp2 = C::rp;
int g (C &c) { return c.[: rp2 :]; }  // { dg-error "'C::p' was removed from 'C'" }
typename [: C::rn :] gn;  // { dg-error "'struct C::N' was removed from 'C'" }
