// obj.name!(...): errors of the macros-only member rule.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval seq one_impl(seq, seq) { return ^^{ 1 }; }

// A raw-token macro and an expression macro of the same name as friends of
// one class.
namespace Both_macros { consteval seq m(seq, seq) { return ^^{ 0 }; } }
struct Both {
  friend consteval seq Both_macros::m(seq, seq);
  [[=std::meta::macro_expr(^^one_impl)]] friend decltype(auto) m(Both&, int) = default;
};
Both b;
int e1 = b.m!(1);

// Friend macros were found: no fallback to namespace scope when the
// call does not match them.
consteval seq pick(seq, seq) { return ^^{ 5 }; }
struct Ann {
  [[=std::meta::macro_expr(^^one_impl)]] friend decltype(auto) pick(Ann&, int) = default;
};
Ann a;
int e2 = a.pick!("no");

// Neither a friend macro nor a macro in scope: the ordinary member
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

// { dg-error "'Both' has both a raw-token macro and expression macros named 'm' as f" "" { target *-*-* } 19 }
// { dg-error "no matching function for call to 'pick.Ann., const char .3..'" "" { target *-*-* } 28 }
// { dg-error "invalid conversion from 'const char.' to 'int' .-fpermissive." "" { target *-*-* } 28 }
// { dg-error "macro 'f' has not been declared" "" { target *-*-* } 34 }
// { dg-error "macro 'data' has not been declared" "" { target *-*-* } 35 }
// { dg-error "'int Base::g.. const' is a member function: macros are declared at nam" "" { target *-*-* } 41 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 44 }
// { dg-error "macro 'f' has not been declared" "" { target *-*-* } 44 }
