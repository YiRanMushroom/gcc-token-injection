// The range of an expression that has an expansion in it is formed with
// the call, not with the place where the expanded tokens are written
// (combination test, 2026-12-02).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
// { dg-additional-options "-fdiagnostics-show-caret" }
#include <meta>
using seq = std::meta::token_sequence;

consteval seq hundred(seq, seq) { return ^^{ 100 }; }
consteval seq plus1(seq, seq) { return ^^{ + 1 }; }
consteval seq bad(seq, seq) { return ^^{ 100 + nullptr }; }
// { dg-error "invalid operands" "" { target *-*-* } .-1 }

static_assert(hundred!() == 200);
// { dg-error "static assertion failed" "" { target *-*-* } .-1 }
/* { dg-begin-multiline-output "" }
 static_assert(hundred!() == 200);
               ~~~~~~~~~~~^~~~~~
   { dg-end-multiline-output "" } */
// The left operand of the expanded + is outside of the expansion: the
// range starts at the call.
static_assert(1 plus1!() == 3);
// { dg-error "static assertion failed" "" { target *-*-* } .-1 }
/* { dg-begin-multiline-output "" }
 static_assert(1 plus1!() == 3);
                 ~~~~~~~~~^~~~
   { dg-end-multiline-output "" } */
int a = bad!();
/* The range is inside the literal.
   { dg-begin-multiline-output "" }
 consteval seq bad(seq, seq) { return ^^{ 100 + nullptr }; }
                                          ~~~~^~~~~~~~~
   { dg-end-multiline-output "" } */
// { dg-prune-output "in expansion of macro" }
// { dg-prune-output "the comparison reduces to" }
