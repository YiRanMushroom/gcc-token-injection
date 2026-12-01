// A raw-token macro that is a static member is called as C::m!(...), with
// an empty receiver; it has no receiver form (decided 2026-12-01).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

struct C {
  static consteval seq m(seq receiver, seq) { return ^^{ \(receiver.size()) }; }
};

static_assert(C::m!() == 0);

C c;
int e1 = c.m!();
int e2 = (&c)->m!();

// { dg-error "member 'static consteval seq C::m.seq, seq.' is a raw-token macro: it" "" { target *-*-* } 17 }
// { dg-error "member 'static consteval seq C::m.seq, seq.' is a raw-token macro: it" "" { target *-*-* } 18 }
