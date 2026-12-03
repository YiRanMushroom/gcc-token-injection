// Uses of members discarded by their own decorators (std::meta::discard):
// the class is processed completely (member function bodies and default
// member initializers are parsed as usual and may use the members), then
// the members' names are unbound.  Later, splicing a reflection formed
// before (of a data member, a static data member, a member function, a
// nested class), an entity token naming one, or a name lookup is an error,
// with a note where it was removed.
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-injection -fmetaclass" }
// { dg-prune-output "in token sequence injected here" }

#include <meta>

using namespace std::meta;

consteval decorator_result dis (info) { return discard (); }

struct C
{
  @dis int p;		// { dg-message "removed here" }
  @dis static int sp;	// { dg-message "removed here" }
  @dis void f ();	// { dg-message "removed here" }
  @dis struct N { };	// { dg-message "removed here" }
  static constexpr info rp = ^^p;
  static constexpr info rsp = ^^sp;
  static constexpr info rf = ^^f;
  static constexpr info rn = ^^N;
  int q = this->[: rp :];	// parsed before the discard: fine
  void h () { (void) [: rsp :]; }
};

constexpr info rp2 = C::rp;
int g (C &c) { return c.[: rp2 :]; }  // { dg-error "'C::p' was removed from 'C'" }
typename [: C::rn :] gn;  // { dg-error "'struct C::N' was removed from 'C'" }
void k () { [: C::rf :] (); }  // { dg-error "'void C::f\\(\\)' was removed from 'C'" }
int s = [: C::rsp :];  // { dg-error "'C::sp' was removed from 'C'" }

// An entity token in an injected token sequence.
consteval { queue_injection (^^{ int k2 = sizeof (\(C::rp)); }); }  // { dg-error "'C::p' was removed from 'C'" }

// A name lookup.
int u = C{}.p;		// { dg-error "'struct C' has no member named 'p'" }
C::N cn;		// { dg-error "'N' in 'struct C' does not name a type" }
