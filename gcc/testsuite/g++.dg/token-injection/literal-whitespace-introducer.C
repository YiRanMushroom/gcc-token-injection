// P3294R2 §4.1 — the introducer is the two tokens `^^` and `{`; whitespace between them is allowed
// DECIDED (see IMPLEMENTATION_NOTES.md): the paper only ever writes them adjacent.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr auto t1 = ^^{ a };
constexpr auto t2 = ^^ { a };
constexpr auto t3 = ^^
  {
    a
  };
static_assert(t1 == t2);
static_assert(t1 == t3);
