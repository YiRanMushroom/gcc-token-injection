// Project design (user decision 2026-12-01): a qualified macro name after the dot, `obj.ns::name!(...)` and `obj->ns::name!(...)`
//
// The qualified name is looked up by ordinary qualified lookup; it need
// not be a class member.  A raw-token macro gets the receiver (M7); an
// annotated function is selected as ns::name(obj, args...), without
// argument-dependent lookup (M8).  If the qualifier names a class,
// `obj.Base::name!(...)` keeps member semantics.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

struct P { int v; };

namespace my {
  consteval auto twice(seq receiver, seq args) -> seq {
    return ^^{ ((\(receiver)).v * 2 + (0 \(args))) };
  }
  consteval auto get(seq receiver, seq) -> seq {
    return std::meta::macro_receiver_is_arrow() ? ^^{ ((\(receiver))->v) } : ^^{ ((\(receiver)).v) };
  }
  consteval auto plus_impl(seq receiver, seq args) -> seq {
    if (receiver.empty()) return ^^{ (1000 + \(std::meta::split_commas(args).size())) };
    return ^^{ ((\(receiver)).v + (\(args))) };
  }
  consteval plus!(this const P&, int) = plus_impl; consteval plus_n!(const P&, int) = plus_impl;
  consteval plus!(this const P&, const char*) = plus_impl; consteval plus_n!(const P&, const char*) = plus_impl;
  namespace inner {
    consteval auto thrice(seq receiver, seq) -> seq { return ^^{ ((\(receiver)).v * 3) }; }
  }
  int not_a_macro;
}
namespace alias = my::inner;

constexpr P p{21};
constexpr const P* pp = &p;

// Raw-token macros.
static_assert(p.my::twice!() == 42);
static_assert(p.my::twice!(+ 1) == 43);         // any tokens
static_assert(p.::my::twice!() == 42);
static_assert(p.my::inner::thrice!() == 63);
static_assert(p.alias::thrice!() == 63);
static_assert(pp->my::get!() == 21 and p.my::get!() == 21);
static_assert(P{4}.my::twice!() == 8);
static_assert(p.my::twice!().my::plus!(1) == 43 + 0 * p.v);     // int is not a P: no ADL, no conversion of 42

// Annotated functions: ns::name(obj, args...).
static_assert(p.my::plus!(1) == 22);
static_assert(p.::my::plus!(1) == 22);
static_assert(pp->my::plus!(1) == 22 + 0);      // selected with *pp; this impl writes `(pp).v`
// Without a receiver both kinds work as before.
static_assert(my::plus_n!(p, 1) == 1002);
static_assert(::my::inner::thrice!() == 0);     // empty receiver: `(().v * 3)`
consteval auto id(seq, seq args) -> seq { return args; }
static_assert(::id!(5) == 5 and my::plus_n!(p, "x") == 1002);

// The qualifier names a class: member semantics.
consteval auto base_impl(seq receiver, seq) -> seq { return ^^{ ((\(receiver)).b + 1) }; }
consteval auto derived_impl(seq receiver, seq) -> seq { return ^^{ ((\(receiver)).b + 2) }; }
namespace Base_macros { consteval auto raw(seq, seq) -> seq { return ^^{ 9 }; } } struct Base {
  int b;
  friend consteval val!(this const Base&) = base_impl;
  friend consteval auto Base_macros::raw(seq, seq) -> seq;
};
struct Derived : Base {
  friend consteval val!(this const Derived&) = derived_impl;
};
constexpr Derived d{{10}};
static_assert(d.val!() == 12 and d.Base::val!() == 11 and d.Derived::val!() == 12);
static_assert(d.Base::raw!() == 9);             // a raw-token member macro of Base
constexpr int e2 = p.Base::val!();              // P is not derived from Base

// Statement position.
namespace my {
  consteval auto set(seq receiver, seq args) -> seq { return ^^{ \(receiver).v = \(args); }; }
}
constexpr int statements() {
  P a{0};
  a.my::set!(4);
  a.::my::set!(a.v + 1)
  return a.v;
}
static_assert(statements() == 5);

// In a template.
template <class T>
constexpr int in_template(const T& t) { return t.my::twice!() + t.my::plus!(1); }
static_assert(in_template(p) == 42 + 22);

// Errors.
constexpr int e3 = p.my::nothing!();
constexpr int e4 = p.my::not_a_macro!();
constexpr int e5 = p.nowhere::twice!();
constexpr int e6 = p.my::plus!(1.5, 2);         // no viable declaration

// { dg-error "no matching function for call to 'plus.int, int.'" "" { target *-*-* } 48 }
// { dg-message "in expansion of macro 'plus'" "" { target *-*-* } 53 }
// { dg-error "request for member 'v' in 'pp', which is of pointer type 'const P. con" "" { target *-*-* } 26 }
// { dg-message "in expansion of macro 'thrice'" "" { target *-*-* } 56 }
// { dg-error "expected primary-expression before '.' token" "" { target *-*-* } 31 }
// { dg-error "'Base' is not a base of 'const P'" "" { target *-*-* } 74 }
// { dg-error "macro 'nothing' has not been declared" "" { target *-*-* } 94 }
// { dg-error "'not_a_macro' is not a macro" "" { target *-*-* } 95 }
// { dg-error "'nowhere' has not been declared" "" { target *-*-* } 96 }
// { dg-error "macro 'twice' has not been declared" "" { target *-*-* } 96 }
// { dg-error "no matching function for call to 'plus.const P., double, int.'" "" { target *-*-* } 97 }
