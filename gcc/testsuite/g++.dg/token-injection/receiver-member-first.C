// Project design (user decision 2026-12-01): `obj.name!(...)` looks at the object's class first
//
//   (a) the class of obj (or a base) has a member `name`: the member path.
//       An annotated member function is an expression macro (M8); anything
//       else selected is an error; nothing else is tried.
//   (b) otherwise a raw-token macro `name` found by unqualified lookup (M7);
//   (c) otherwise the free annotated functions, as name(obj, args...) (M8).
//
// A receiver that is not of class type goes straight to (b), (c).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

// A raw-token macro `debug` at namespace scope...
consteval auto debug(seq receiver, seq args) -> seq { return ^^{ 100 }; }
// ...and classes with and without a member of that name.
consteval auto member_impl(seq receiver, seq args) -> seq {
  return std::meta::macro_receiver_is_arrow() ? ^^{ ((\(receiver))->v + 1) } : ^^{ ((\(receiver)).v + 1) };
}
struct WithMember {
  int v;
  [[=std::meta::macro_expr(^^member_impl)]] decltype(auto) debug() const;
};
struct Derived : WithMember { };
struct Without { int v; };

constexpr WithMember w{1};
constexpr Derived d{{5}};
constexpr Without n{1};
static_assert(w.debug!() == 2);                 // (a): the member, not the global raw-token macro
static_assert(d.debug!() == 6);                 // (a): a member of a base
static_assert(n.debug!() == 100);               // (b)
static_assert(debug!() == 100);                 // no receiver: M4 as before
constexpr const WithMember* pw = &w;
constexpr const Without* pn = &n;
static_assert(pw->debug!() == 2);
static_assert(pn->debug!() == 100);
// Not a class: (b).
constexpr int i = 0;
static_assert(i.debug!() == 100 and pw.debug!() == 100);

// (a) has no fallback: the member is not viable for these arguments, and
// the raw-token macro (which takes any tokens) is not tried.
constexpr int e1 = w.debug!(1, 2);
constexpr int e2 = w.debug!(int + );
// (a): a member that is not an expression macro.
struct Plain {
  int debug;
  int size() const;
  static consteval auto raw(seq receiver, seq) -> seq { return ^^{ 7 }; }
};
consteval auto size(seq, seq) -> seq { return ^^{ 3 }; }
constexpr Plain p{};
constexpr int e3 = p.debug!();                  // a data member
constexpr int e4 = p.size!();                   // an unannotated member function
constexpr int e5 = p.raw!();                    // also for a member that is a raw-token macro function
static_assert(Plain::raw!() == 7);              // which is still a macro under its qualified name (M4)
static_assert(n.size!() == 3);

// (c) unchanged: no member, no raw-token macro.
consteval auto free_impl(seq receiver, seq args) -> seq { return ^^{ ((\(receiver)).v * 10) }; }
[[=std::meta::macro_expr(^^free_impl)]] decltype(auto) times_ten(const Without&);
[[=std::meta::macro_expr(^^free_impl)]] decltype(auto) times_ten(const WithMember&);
static_assert(n.times_ten!() == 10 and w.times_ten!() == 10);

// Statement position: a statement macro only where the raw-token macro is
// meant.
consteval auto set(seq receiver, seq args) -> seq { return ^^{ \(receiver).v = \(args); }; }
consteval auto set_impl(seq receiver, seq args) -> seq { return ^^{ ((\(receiver)).v = 2 * (\(args))) }; }
struct Setter {
  int v;
  [[=std::meta::macro_expr(^^set_impl)]] decltype(auto) set(int);
};
constexpr int statements() {
  Without a{0};
  Setter s{0};
  a.set!(4);                                    // (b): statements, the `;` is part of the expansion
  s.set!(4);                                    // (a): an expression statement
  a.set!(s.v + 1)                               // (b)
  return a.v * 100 + s.v;
}
static_assert(statements() == 908);

// In a template the receiver's type may not be known: then a visible
// raw-token macro is taken at once (KNOWN_ISSUES.md), and without one the
// decision between (a) and (c) is made at instantiation.
template <class T>
constexpr int in_template(const T& t) { return t.times_ten!(); }
struct OwnTimes {
  int v;
  [[=std::meta::macro_expr(^^member_impl)]] decltype(auto) times_ten() const;
};
static_assert(in_template(n) == 10);            // (c)
static_assert(in_template(OwnTimes{4}) == 5);   // (a)
template <class T>
constexpr int raw_in_template(const T& t) { return t.debug!(); }
static_assert(raw_in_template(w) == 100);       // dependent receiver: (b) although T has a member `debug`
template <class T>
constexpr int known_in_template(const T&) { return w.debug!(); }
static_assert(known_in_template(0) == 2);       // not dependent: (a)

// { dg-error "no matching function for call to 'WithMember::debug.int, int. const'" "" { target *-*-* } 47 }
// { dg-error "expected primary-expression before 'int'" "" { target *-*-* } 48 }
// { dg-error "expected '.' to end the arguments of expression macro 'debug'" "" { target *-*-* } 48 }
// { dg-error "member 'Plain::debug' is not a macro" "" { target *-*-* } 57 }
// { dg-error "'size!' selects 'int Plain::size.. const', which is not an expression" "" { target *-*-* } 58 }
// { dg-error "member 'static consteval seq Plain::raw.seq, seq.' is a raw-token macr" "" { target *-*-* } 59 }
