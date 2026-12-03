// Macros in templates, round 3: lookup in a deferred region as of the
// definition.  A raw-token macro declared after the template is not seen
// (and is diagnosed as such); an ordinary function declared after it is
// not seen either.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>
using seq = std::meta::token_sequence;
consteval seq id(seq, seq a) { return ^^{ (\(a)) }; }

template <class T> int f1() { return later!(); }	// { dg-error "macro 'later' was not declared at the point of definition of the template" }
consteval seq later(seq, seq) { return ^^{ 1 }; }	// { dg-message "declared here, after the template" }
int x1 = f1<int>();

template <class T> int f2() { return id!(h()); }	// { dg-error "'h' was not declared in this scope" }
int h() { return 2; }
int x2 = f2<int>();
// { dg-message "in token sequence injected here" "" { target *-*-* } 12 }
// { dg-message "in expansion of macro 'id'" "" { target *-*-* } 16 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 16 }
// { dg-error "there are no arguments to .h. that depend on a template parameter" "" { target *-*-* } 16 }
