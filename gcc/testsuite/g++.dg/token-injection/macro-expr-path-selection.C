// Project design (milestones-r1.md M8): which kind of macro `name!(...)` and `obj.name!(...)` is.  Decided by name lookup alone (open decision, see IMPLEMENTATION_NOTES.md M8)
//
//   name!(...)      lookup of `name` finds functions and one of them is
//                   annotated macro_expr: expression macro.  Finds anything
//                   else: raw-token macro (M4).  Finds nothing (unqualified):
//                   expression macro, argument-dependent lookup may find it.
//   obj.name!(...)  unqualified lookup of `name` finds functions none of
//                   which is annotated: raw-token macro with a receiver (M7).
//                   Otherwise: expression macro selected as obj.name(...),
//                   or, if obj has no member functions `name`, as
//                   name(obj, ...).
//
// The drafts chose by "do the arguments parse as expressions"; that is not
// done: an expression macro's arguments must be expressions.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto raw_count(seq, seq args) -> seq { return ^^{ \(args.size()) }; }
consteval auto id_impl(seq, seq args) -> seq { return args; }
[[=std::meta::macro_expr(^^id_impl)]] decltype(auto) expr_id(int);

// A raw-token macro takes anything; an expression macro needs expressions.
static_assert(raw_count!(int + const 3) == 4);
constexpr int e1 = expr_id!(int + const 3);

// One overload set with a raw-token function and an annotated declaration:
// an annotated declaration is found, so every `both!` is an expression
// macro call.
consteval auto both(seq, seq) -> seq { return ^^{ 100 }; }
[[=std::meta::macro_expr(^^id_impl)]] decltype(auto) both(int);
static_assert(both!(5) == 5);
constexpr int e2 = both!(int);                  // no fallback to the raw-token function
constexpr int e3 = both!("text");               // no viable declaration, no fallback
constexpr int e4 = both!(^^{ a }, ^^{ b });     // selects the unannotated function
// The raw-token function is still an ordinary function.
static_assert(both(^^{ }, ^^{ }) == ^^{ 100 });

// Lookup decides per call, at the point of use.
consteval auto late(seq, seq args) -> seq { return ^^{ \(args.size()) }; }
static_assert(late!(1 + 2) == 3);               // raw: three tokens
consteval auto late_impl(seq, seq args) -> seq { return ^^{ (\(args)) * 3 }; }
[[=std::meta::macro_expr(^^late_impl)]] decltype(auto) late(int);
static_assert(late!(1 + 2) == 9);               // an annotated `late` is now found

// A raw-token macro in an inner scope hides an annotated declaration.
namespace inner {
  consteval auto expr_id(seq, seq) -> seq { return ^^{ -1 }; }
  static_assert(expr_id!(7) == -1);
  static_assert(::expr_id!(7) == 7);
}

// Receiver form.
consteval auto val(seq receiver, seq) -> seq { return ^^{ ((\(receiver)).v + 1000) }; }
consteval auto member_val_impl(seq receiver, seq) -> seq { return ^^{ (\(receiver)).v }; }
struct S {
  int v;
  [[=std::meta::macro_expr(^^member_val_impl)]] decltype(auto) val() const;
  [[=std::meta::macro_expr(^^member_val_impl)]] decltype(auto) only_member() const;
};
constexpr S s{1};
static_assert(s.val!() == 1001);                // the visible raw-token macro wins
static_assert(s.only_member!() == 1);           // no raw-token macro of that name: the member
namespace no_raw {
  int val;                                      // hides ::val here
  static_assert(s.val!() == 1);                 // lookup finds a non-function: the member
}

// `name!(...)` without a receiver finds members only where ordinary lookup
// does.
constexpr int e5 = only_member!();

// obj.name!(...) with no member `name`: the free declarations, called with
// the object first.
consteval auto free_val_impl(seq receiver, seq args) -> seq {
  return ^^{ ((\(receiver)).v + (\(args))) };
}
[[=std::meta::macro_expr(^^free_val_impl)]] decltype(auto) plus(const S&, int);
static_assert(s.plus!(41) == 42);
constexpr const S* ps = &s;
consteval auto free_ptr_impl(seq receiver, seq args) -> seq {
  return ^^{ ((\(receiver))->v + (\(args))) };
}
[[=std::meta::macro_expr(^^free_ptr_impl)]] decltype(auto) pplus(const S&, int);
static_assert(ps->pplus!(41) == 42);            // selected with `*ps` as first argument; receiver is `ps`
constexpr int e6 = s.plus!("x");

// { dg-error "expected primary-expression before 'int'" "" { target *-*-* } 28 }
// { dg-error "expected '.' to end the arguments of expression macro 'expr_id'" "" { target *-*-* } 28 }
// { dg-error "expected primary-expression before 'int'" "" { target *-*-* } 36 }
// { dg-error "expected '.' to end the arguments of expression macro 'both'" "" { target *-*-* } 36 }
// { dg-error "no matching function for call to 'both.const char .5..'" "" { target *-*-* } 37 }
// { dg-error "invalid conversion from 'const char.' to 'int' .-fpermissive." "" { target *-*-* } 37 }
// { dg-error "'both!' selects 'consteval seq both.seq, seq.', which is not an expres" "" { target *-*-* } 38 }
// { dg-error "macro 'only_member' has not been declared" "" { target *-*-* } 74 }
// { dg-error "no matching function for call to 'plus.const S., const char .2..'" "" { target *-*-* } 89 }
// { dg-error "invalid conversion from 'const char.' to 'int' .-fpermissive." "" { target *-*-* } 89 }
