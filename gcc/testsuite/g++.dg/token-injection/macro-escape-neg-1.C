// A macro expansion may not close the function definition in which the
// macro is called (user decision 2026-12-02).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
#include <meta>
using seq = std::meta::token_sequence;
struct S { int v; };
consteval seq obrace(seq, seq) { return std::meta::tokenize("{"); }
consteval seq cbrace(seq, seq) { return std::meta::tokenize("}"); }
consteval seq cbrace_r(seq, seq) { return std::meta::tokenize("}"); }
consteval seq close_open(seq, seq) { return std::meta::tokenize("} void next_fn() {"); }
consteval seq whole_fn(seq, seq) { return std::meta::tokenize("int made() { return 1; }"); }
consteval seq fn_head(seq, seq) { return std::meta::tokenize("int headed() {"); }
consteval seq class_head(seq, seq) { return std::meta::tokenize("struct Made { int m;"); }
consteval seq ns_head(seq, seq) { return std::meta::tokenize("namespace made_ns { int in_ns = 1;"); }
void e1() { cbrace!() }

// { dg-error "the expansion of macro 'cbrace' closes the function definition in which the macro is called" "" { target *-*-* } 9 }
// { dg-prune-output "in expansion of macro" }
// { dg-excess-errors "what the stray tokens after the escape give" }
