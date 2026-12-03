// Macros in templates, round 3: a macro call in a template that does not
// depend on a template parameter is diagnosed at the instantiation, and not
// at all if the template is not instantiated.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>
using seq = std::meta::token_sequence;

consteval seq bad1(seq, seq) { return ^^{ undeclared_1 }; } // { dg-error "'undeclared_1' was not declared" }
consteval seq bad2(seq, seq) { return ^^{ undeclared_2 }; } // { dg-error "'undeclared_2' was not declared" }

template <class T> int never() { return bad1!(); }
template <class T> int once() { return bad1!(); }	// { dg-message "in expansion of macro 'bad1'" }
int x = once<int>();					// { dg-message "required from here" }

// Out of a block: the call waits as one expression.
template <class T> struct D { int d = bad2!(); };	// { dg-message "in expansion of macro 'bad2'" }
D<int> dd;						// { dg-message "required from here" }
// { dg-message "in token sequence injected here" "" { target *-*-* } 14 }
// { dg-prune-output "In injected member" }
