// Deferred regions: what is diagnosed, and when.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro -Wreturn-type" }
#include <meta>
using seq = std::meta::token_sequence;

struct S { int v; };
consteval seq nothing(seq, seq) { return ^^{ }; }

// Code before the call is checked at the definition.
template <class T> int f1(T t) {
  int a = undeclared_before;	// { dg-error "not declared" }
  t.nothing!();
  return a;
}

// The deferred region is not checked at the definition...
template <class T> int f2(T t) {
  t.nothing!();
  return undeclared_after;
}

// ... but at the instantiation.
template <class T> int f3(T t) {
  t.nothing!();
  return undeclared_inst;	// { dg-error "not declared" }
}
int x3 = f3(S{1});

// A missing return is found at the instantiation.
template <class T> int f4(T t) {
  t.nothing!();
}				// { dg-warning "no return statement" }
int x4 = f4(S{1});

// A raw-token macro found by the instantiation only was not visible at the
// definition: say so.
template <class T> int f5(T t) {
  return t.later!();		// { dg-error "macro .later. was not declared at the point of definition of the template" }
}
consteval seq later(seq r, seq) { return ^^{ \(r).v }; }	// { dg-message "declared here" }
int x5 = f5(S{1});
// { dg-message "in token sequence injected here" "" { target *-*-* } 25 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 39 }
