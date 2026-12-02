// P4380R1 §3, project form (macro_expr) — without -fproc-macro there is no `!` call and no expansion through an annotated operator; an annotated declaration is an ordinary undefined function
// PROJECT DESIGN.  The impl is an ordinary consteval function and needs only
// -ftoken-injection.
// TODO(api): whether `std::meta::macro_expr` is declared in <meta> without
// -fproc-macro.  Assumed yes (it is an ordinary annotation value), so that a
// header using it still compiles without the flag; the return-type rule and
// the expansion are part of -fproc-macro.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto twice_impl(seq, seq args) -> seq { return ^^{ (\(args)) * 2 }; }
consteval auto or_impl(seq, seq args) -> seq { return ^^{ true }; }

[[=std::meta::macro_expr(^^twice_impl)]]
decltype(auto) twice(int x) = default;

struct Bool {
  bool b;
  [[=std::meta::macro_expr(^^twice_impl)]] friend decltype(auto) self(const Bool&) = default;
  [[=std::meta::macro_expr(^^or_impl)]]    friend decltype(auto) operator or(const Bool&, bool) = default;
};
constexpr Bool x{true};

// The annotation is there to be read.
static_assert(annotations_of(^^twice).size() == 1);

constexpr int a = twice!(1);
constexpr int b = x.self!();
// Without -fproc-macro the declarations cannot be defaulted, and ordinary
// calls of them are ordinary errors: a deduced return
// type and no definition.
constexpr int c = twice(1);
constexpr bool d = x or false;

// { dg-error "'decltype.auto. twice.int.' cannot be defaulted" "" { target *-*-* } 19 }
// { dg-error "'decltype.auto. self.const Bool..' cannot be defaulted" "" { target *-*-* } 23 }
// { dg-error "'decltype.auto. operator...const Bool., bool.' cannot be defaulted" "" { target *-*-* } 24 }
// { dg-error "use of 'decltype.auto. twice.int.' before deduction of 'auto'" "" { target *-*-* } 31 }
// { dg-error "invalid conversion from 'decltype.auto. ....int.' to 'int' .-fpermissi" "" { target *-*-* } 31 }
// { dg-error "conversion from pointer type 'decltype.auto. ....int.' to arithmetic t" "" { target *-*-* } 31 }
// { dg-error "'const struct Bool' has no member named 'self'" "" { target *-*-* } 32 }
// { dg-error "use of 'decltype.auto. twice.int.' before deduction of 'auto'" "" { target *-*-* } 36 }
// { dg-error "use of 'decltype.auto. operator...const Bool., bool.' before deduction" "" { target *-*-* } 37 }
