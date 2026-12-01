// P4380R1 §3.4, project form (macro_expr) — macro_expr on unary operator declarations (prefix, postfix, member and non-member)
// PROJECT DESIGN (milestones-r1.md M8, operator form).
// DECISION NEEDED: operand passing for the operator form — receiver empty, args = the operands' tokens joined by commas.
// A unary operator has one operand, so args is exactly its tokens; for a
// member operator the object operand is still passed in args, not as the
// receiver.
// DECISION NEEDED: postfix `++` / `--` — is the dummy int operand represented in args?
// Assumed: no; args is the one written operand.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <concepts>
#include <meta>

using seq = std::meta::token_sequence;

struct V { int x; };

consteval auto neg_impl(seq receiver, seq args) -> seq {
  if (not receiver.empty()) throw "operator form passes no receiver";
  return ^^{ ::V{-(\(args)).x} };
}
consteval auto not_impl(seq, seq args) -> seq { return ^^{ ((\(args)).x == 0) }; }
consteval auto deref_impl(seq, seq args) -> seq { return ^^{ ((\(args)).x) }; }
consteval auto count_impl(seq, seq args) -> seq { return ^^{ \(args.size()) }; }

[[=std::meta::macro_expr(^^neg_impl)]] decltype(auto) operator-(V);
[[=std::meta::macro_expr(^^not_impl)]] decltype(auto) operator!(V);

struct W {
  int x;
  [[=std::meta::macro_expr(^^deref_impl)]] decltype(auto) operator*() const;
  [[=std::meta::macro_expr(^^count_impl)]] decltype(auto) operator~() const;
  [[=std::meta::macro_expr(^^count_impl)]] decltype(auto) operator++(int);
  [[=std::meta::macro_expr(^^count_impl)]] decltype(auto) operator++();
};

constexpr V v{3};
static_assert((-v).x == -3);
static_assert((- -v).x == 3);
static_assert(not !v and !V{0});
static_assert(std::same_as<decltype(-v), V>);

constexpr W w{5};
static_assert(*w == 5);
static_assert(std::same_as<decltype(*w), const int&>);  // ((w).x) is an lvalue
static_assert(~w == 1);                 // args: w
static_assert(~W{1} == 4);              // args: W { 1 }
static_assert(~(w) == 3);               // args: ( w ) — the operand as written
W m{0};
static_assert(m++ == 1);                // args: m
static_assert(++m == 1);

// The binary `-` is not declared: only the unary one expands.
V e1 = v - v;

// { dg-error "no match for 'operator-' in 'v - v' .operand types are 'const V' and '" "" { target *-*-* } 55 }
