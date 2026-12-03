// Round 3: errors of the declaration syntax of expression macros.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>
using seq = std::meta::token_sequence;
consteval seq one_impl(seq, seq) { return ^^{ 1 }; }
struct S { int v; };

consteval recv!(this const S& s) = one_impl;
consteval plain!(int) = one_impl;
int a = recv!(S{1});		// { dg-error "declared with 'this'; they are called as 'obj.recv!" }
int b = S{1}.plain!();		// { dg-error "macro 'plain' has not been declared|declared without 'this'" }

// An overloaded macro name has no single reflection.
consteval ovl!(int) = one_impl;
consteval ovl!(double) = one_impl;
constexpr auto r = ^^ovl;	// { dg-error "names more than one declaration of an expression macro" }

void g() {
  consteval local!(int) = one_impl;	// { dg-error "declared at namespace or class scope" }
}
consteval noimpl!(int);		// { dg-error "expected '= implementation'" }
// { dg-prune-output "declaration does not declare anything" }
