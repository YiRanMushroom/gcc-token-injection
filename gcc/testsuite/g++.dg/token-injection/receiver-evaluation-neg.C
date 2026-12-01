// Project design (milestones-r1.md M7): the compiler parses the receiver once to find its extent; errors found by that parse are reported even if the macro never pastes the receiver
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;
struct Box { int v; };
consteval auto ignore(seq, seq) -> seq { return ^^{ 0 }; }

// Side effects of the compiler's own parse of the receiver (decided as
// drafted).
// milestones-r1.md: "the expression tree is discarded (side effects of this
// parse are kept)".  A receiver that contains a lambda-expression, or that
// instantiates a template, does so once in that parse and once more per
// paste in the expansion.  Accepted: the discarded parse leaves an
// unused closure type and already-instantiated specializations behind and
// evaluates nothing.  Errors found by that parse are reported even if the
// macro never pastes the receiver:
template <class T> struct Strict { static_assert(sizeof(T) > 1); int v; };
int unused1 = [] { return Box{1}; }().ignore!();
int unused2 = Strict<char>{}.ignore!();
int unused3 = undeclared_name.ignore!();

// { dg-error "static assertion failed" "" { target *-*-* } 20 }
// { dg-error "'undeclared_name' was not declared in this scope" "" { target *-*-* } 23 }
