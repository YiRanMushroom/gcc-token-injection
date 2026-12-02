// Project design (milestones-r1.md M8, operator form): which operator expressions expand, and what `args` holds for each
//
//   a @ b, a @= b, a = b    receiver: tokens of a; args: tokens of b
//   @a, a++, a--            receiver: tokens of a; args: empty
//   a[i], a[i, j]           receiver: tokens of a; args: tokens between the brackets
//
// The same shape as a.f!(b), for a member operator or not (user decision
// 2026-12-01).  Prefix and postfix ++ / -- are different declarations and
// so can have different implementations; an implementation shared by both
// cannot tell them apart.  Not supported
// (KNOWN_ISSUES.md): operator(), operator->, operator->*, the comma
// operator, rewritten candidates, fold-expressions, `operator@(a, b)`
// written as a call.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto count_impl(seq receiver, seq args) -> seq {
  return ^^{ \(receiver.size() * 10 + args.size()) };
}
consteval auto pieces_impl(seq, seq args) -> seq {
  return ^^{ \(std::meta::split_commas(args).size()) };
}
consteval auto first_impl(seq receiver, seq) -> seq {
  return ^^{ (\(receiver)).v };
}

struct A {
  int v;
  [[=std::meta::macro_expr(^^count_impl)]]  friend decltype(auto) operator+=(const A&, int) = default;
  [[=std::meta::macro_expr(^^count_impl)]]  friend decltype(auto) operator=(const A&, const char*) = default;
  [[=std::meta::macro_expr(^^count_impl)]]  friend decltype(auto) operator[](const A&, int) = default;
  [[=std::meta::macro_expr(^^pieces_impl)]] friend decltype(auto) operator[](const A&, int, int) = default;
  [[=std::meta::macro_expr(^^count_impl)]]  friend decltype(auto) operator--(const A&, int) = default;
  [[=std::meta::macro_expr(^^count_impl)]]  friend decltype(auto) operator--(const A&) = default;
  [[=std::meta::macro_expr(^^count_impl)]]  friend decltype(auto) operator&(const A&) = default;
  [[=std::meta::macro_expr(^^first_impl)]]  friend decltype(auto) operator<<(const A&, int) = default;
};
[[=std::meta::macro_expr(^^count_impl)]] decltype(auto) operator<(A, A) = default;
[[=std::meta::macro_expr(^^count_impl)]] decltype(auto) operator%(A, int) = default;

constexpr A a{7};
static_assert((a += 1 + 2) == 13);              // a | 1 + 2
static_assert((a = "x") == 11);                 // a | "x"
static_assert(a[1 + 1] == 13);                  // a | 1 + 1
static_assert(a[(1)] == 13);                    // a | ( 1 )
static_assert(a[1, 2] == 2);                    // a | 1 , 2: two pieces in args
static_assert(a-- == 10);
static_assert(--a == 10);
static_assert(&a == 10);
static_assert((a < a) == 11);
static_assert((a << 1) == 7);                   // the expansion: (a).v

// The operands as written: tokens, parentheses included, nothing evaluated
// or converted.
static_assert(((a) % (2)) == 33);               // ( a ) | ( 2 )
static_assert((A{1} % (2 * 3)) == 45);          // A { 1 } | ( 2 * 3 )
static_assert((a % 1 + 2 * 3) == 17);            // precedence as written: (a % 1) + (2 * 3)

// Operands are other macro calls or expansions.
consteval auto two(seq, seq) -> seq { return ^^{ 2 }; }
static_assert((a % two!()) == 14);              // a | two ! ( )

// In a default member initializer and a default argument.
struct Holder {
  int n = a % 1;
  constexpr int get(int k = (a < a)) const { return n + k; }
};
static_assert(Holder{}.get() == 22);

// Built-in and ordinary operators are untouched; an unannotated operator
// is an ordinary call.
struct B { int v; };
constexpr int operator%(B b, int k) { return b.v % k; }
static_assert(B{7} % 4 == 3 and 7 % 4 == 3);

// Not supported forms.  operator() cannot be a non-member, so it cannot be
// an expression macro (macros are not members).
int e1 = operator%(a, 1);
struct C {
  [[=std::meta::macro_expr(^^count_impl)]] friend decltype(auto) operator()(const C&, int) = default;
  [[=std::meta::macro_expr(^^count_impl)]] friend decltype(auto) operator==(const C&, const C&) = default;
};
constexpr C c{};
int e2 = c(1);
bool e3 = c != c;                               // rewritten from operator==

// { dg-error "expression macro 'decltype.auto. operator..A, int.' is selected by a c" "" { target *-*-* } 82 }
// { dg-error "'decltype.auto. operator...const C., int.' must be a member function" "" { target *-*-* } 84 }
// { dg-error "no match for call to '.const C. .int.'" "" { target *-*-* } 88 }
// { dg-error "expression macro 'decltype.auto. operator==.const C., const C..' is se" "" { target *-*-* } 89 }
