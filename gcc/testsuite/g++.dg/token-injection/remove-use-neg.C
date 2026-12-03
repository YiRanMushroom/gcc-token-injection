// Uses of members discarded by their own decorators (std::meta::discard):
// the class is processed completely (member function bodies and default
// member initializers are parsed as usual and may use the members), then
// the members' names are unbound.  Since adversarial round 1 (rule 13) a
// discarded member still exists: splicing a reflection formed before (of a
// static data member, a member function, a nested class) or an entity
// token naming one works; a name lookup does not find it, with a note
// where it was removed.  A non-static data member cannot be discarded
// (rule 7).
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-injection -fmetaclass" }
// { dg-prune-output "in token sequence injected here" }

#include <meta>

using namespace std::meta;

consteval decorator_result dis (info) { return discard (); }

struct C
{
  @dis int p;		// { dg-error "a non-static data member cannot be discarded" }
  @dis static int sp;	// { dg-message "removed from 'C' here" }
  @dis void f () { }
  @dis struct N { };
  static constexpr info rsp = ^^sp;
  static constexpr info rf = ^^f;
  static constexpr info rn = ^^N;
  void h () { (void) [: rsp :]; }
};

typename [: C::rn :] gn;
void k (C &c) { c.[: C::rf :] (); }
int s = [: C::rsp :];

// An entity token in an injected token sequence.
consteval { queue_injection (^^{ int k2 = sizeof (\(C::rn)); }); }

// A name lookup.
int u = C::sp;		// { dg-error "'sp' is not a member of 'C'" }
C::N cn;		// { dg-error "'N' in 'struct C' does not name a type" }
