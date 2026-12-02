// A macro call that waits for the instantiation in a signature is mangled
// by what is written, not by its number in the translation unit
// (KNOWN_ISSUES 209): this translation unit has more such calls before the
// shared declarations than macro-mangle-two-tu-aux.cc, which defines the
// specializations called here.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
// { dg-additional-sources "macro-mangle-two-tu-aux.cc" }
#include <meta>
using seq = std::meta::token_sequence;
consteval seq other(seq r, seq) { return ^^{ (\(r)).v }; }
template <class T> auto shift1(T t) -> decltype(t.other!());
template <class T> auto shift2(T t) -> decltype(t.other!(1 2 3));
#include "macro-mangle-two-tu.h"

int main ()
{
  A a;
  if (f (a) != 3 || g (a) != 4 || k (5) != 6)
    __builtin_abort ();
}
