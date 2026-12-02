// An exception thrown by the innermost macro of a chain: the error is at
// the call of that macro and the chain names it (combination test,
// 2026-12-02).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
#include <meta>
using seq = std::meta::token_sequence;
consteval seq inner(seq, seq a) { if (a.size() > 1) throw "inner! takes one token"; return a; }
consteval seq outer(seq, seq a) { return ^^{ inner!(\(a) \(a)) }; }	// { dg-error "46:uncaught exception" }
// { dg-message "46:in expansion of macro 'inner'" "" { target *-*-* } .-1 }
int v = outer!(3);	// { dg-message "9:in expansion of macro 'outer'" }
// At the outermost level the error is at the call.
int w = inner!(1 2);	// { dg-error "9:uncaught exception" }
