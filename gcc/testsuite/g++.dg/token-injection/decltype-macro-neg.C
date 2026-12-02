// A macro call that waits for the instantiation is printed as written.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
#include <meta>
using seq = std::meta::token_sequence;
consteval seq getv(seq r, seq) { return ^^{ (\(r)).v }; }	// { dg-error "'struct B' has no member named 'v'" }
struct B { };
template <class T> auto f(T t) -> decltype(t.getv!());	// { dg-message "candidate 1: 'template<class T> decltype \\(t.getv!\\(\\)\\) f\\(T\\)'" }
int x = f(B{});	// { dg-error "no matching function for call to 'f\\(B\\)'" }
// { dg-prune-output "in expansion of macro" }
// { dg-prune-output "In substitution of" }
// { dg-prune-output "required from here" }
// { dg-prune-output "there is 1 candidate" }
// { dg-prune-output "substitution of deduced template arguments" }
