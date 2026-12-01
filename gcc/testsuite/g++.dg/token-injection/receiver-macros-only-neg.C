// obj.name!(...): errors of the macros-only member rule.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval seq one_impl(seq, seq) { return ^^{ 1 }; }

// A raw-token macro and an expression macro of the same name in one class.
struct Both {
  static consteval seq m(seq, seq) { return ^^{ 0 }; }
  [[=std::meta::macro_expr(^^one_impl)]] decltype(auto) m(int);
};
Both b;
int e1 = b.m!(1);

// Member macros were found: no fallback to namespace scope when the
// call does not match them.
consteval seq pick(seq, seq) { return ^^{ 5 }; }
struct Ann {
  [[=std::meta::macro_expr(^^one_impl)]] decltype(auto) pick(int);
};
Ann a;
int e2 = a.pick!("no");

// Neither a member macro nor a macro in scope: the ordinary member
// function does not count.
struct Plain { int f() const { return 0; } int data; };
Plain p;
int e3 = p.f!();
int e4 = p.data!();

// A class qualifier: only that class.
struct Base { int g() const { return 0; } };
struct D : Base { };
D d;
int e5 = d.Base::g!();

// In a template the same errors come at instantiation.
template <class T> int use(T t) { return t.f!(); }
int e6 = use(Plain{});

// { dg-error "'Both' has both a raw-token macro and expression macros named 'm'" "" { target *-*-* } 17 }
// { dg-error "no matching function for call to 'pick.const char .3..'" "" { target *-*-* } 26 }
// { dg-error "invalid conversion from 'const char.' to 'int' .-fpermissive." "" { target *-*-* } 26 }
// { dg-error "macro 'f' has not been declared" "" { target *-*-* } 32 }
// { dg-error "macro 'data' has not been declared" "" { target *-*-* } 33 }
// { dg-error "'Base' has no member macro named 'g'" "" { target *-*-* } 39 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 42 }
// { dg-error "macro 'f' has not been declared" "" { target *-*-* } 42 }
