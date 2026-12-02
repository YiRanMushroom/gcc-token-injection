// In a template, the rest of a block that waits for the instantiation is
// delimited by the braces of the source: a brace opened before the
// dependent call cannot be closed by its expansion, and the expansion
// cannot close the block.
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

// The expansion closes the block at instantiation.
template <class T> void e1(T t) {
  { t.cbrace_r!(); }
}
int x1 = (e1(S{1}), 0);
// { dg-error "the expansion of macro 'cbrace_r' closes the block in which the macro is called; in a template, the part of a block that waits for the instantiation cannot be left by an expansion" "" { target *-*-* } 12 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 21 }

// The source is not balanced: nothing delimits the region.
template <class T> void e2(T t) { { t.cbrace_r!();	// { dg-error "the rest of the block after this macro call, which waits for the instantiation, cannot be delimited" }
// { dg-message "a macro call in this function template waits for the instantiation with the rest of its block" "" { target *-*-* } .-1 }
// { dg-excess-errors "the missing brace at the end of input" }
