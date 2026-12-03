// Round 3: errors of the new call forms.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>
using seq = std::meta::token_sequence;

struct S { int v; };
int plain(int);
consteval seq one(seq, seq) { return ^^{ 1 }; }
struct Lib { friend consteval seq one(seq, seq); };

int a = [:^^S:]!();		// { dg-error "does not designate a macro" }
int b = [:^^plain:]!(1);	// { dg-error "does not designate a macro" }
int c = Lib::two!();		// { dg-error "'Lib' has no friend macro named 'two'" }
template <std::meta::info F> int f() { return [:F:]!(); }	// { dg-error "does not designate a macro" }
int d = f<^^plain>();		// { dg-message "required from here" }
// { dg-prune-output "a macro is" }
// { dg-message "in token sequence injected here" "" { target *-*-* } 16 }
