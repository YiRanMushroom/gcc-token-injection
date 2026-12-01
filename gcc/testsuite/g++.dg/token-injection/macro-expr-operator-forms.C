// Project design (milestones-r1.md M8, operator form): which operator expressions expand, and what `args` holds for each
//
//   a @ b, a @= b, a = b    args: tokens of a , tokens of b
//   @a, a++, a--            args: tokens of a
//   a[i], a[i, j]           args: tokens of a , tokens between the brackets
//
// The receiver is always empty, also for a member operator.  Not supported
// (KNOWN_ISSUES.md): operator(), operator->, operator->*, the comma
// operator, rewritten candidates, fold-expressions, `operator@(a, b)`
// written as a call.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto count_impl(seq receiver, seq args) -> seq {
  if (not receiver.empty()) throw "operator form passes no receiver";
  return ^^{ \(args.size()) };
}
consteval auto pieces_impl(seq, seq args) -> seq {
  return ^^{ \(std::meta::split_commas(args).size()) };
}
consteval auto first_impl(seq, seq args) -> seq {
  return ^^{ (\(std::meta::split_commas(args)[0])).v };
}

struct A {
  int v;
  [[=std::meta::macro_expr(^^count_impl)]]  decltype(auto) operator+=(int) const;
  [[=std::meta::macro_expr(^^count_impl)]]  decltype(auto) operator=(const char*) const;
  [[=std::meta::macro_expr(^^count_impl)]]  decltype(auto) operator[](int) const;
  [[=std::meta::macro_expr(^^pieces_impl)]] decltype(auto) operator[](int, int) const;
  [[=std::meta::macro_expr(^^count_impl)]]  decltype(auto) operator--(int) const;
  [[=std::meta::macro_expr(^^count_impl)]]  decltype(auto) operator--() const;
  [[=std::meta::macro_expr(^^count_impl)]]  decltype(auto) operator&() const;
  [[=std::meta::macro_expr(^^first_impl)]]  decltype(auto) operator<<(int) const;
};
[[=std::meta::macro_expr(^^count_impl)]] decltype(auto) operator<(A, A);
[[=std::meta::macro_expr(^^count_impl)]] decltype(auto) operator%(A, int);

constexpr A a{7};
static_assert((a += 1 + 2) == 5);               // a , 1 + 2
static_assert((a = "x") == 3);                  // a , "x"
static_assert(a[1 + 1] == 5);                   // a , 1 + 1
static_assert(a[(1)] == 5);                     // a , ( 1 )
static_assert(a[1, 2] == 3);                    // a , 1 , 2: three pieces
static_assert(a-- == 1);
static_assert(--a == 1);
static_assert(&a == 1);
static_assert((a < a) == 3);
static_assert((a << 1) == 7);                   // the expansion: (a).v

// The operands as written: tokens, parentheses included, nothing evaluated
// or converted.
static_assert(((a) % (2)) == 7);                // ( a ) , ( 2 )
static_assert((A{1} % (2 * 3)) == 10);          // A { 1 } , ( 2 * 3 )
static_assert((a % 1 + 2 * 3) == 9);            // precedence as written: (a % 1) + (2 * 3)

// Operands are other macro calls or expansions.
consteval auto two(seq, seq) -> seq { return ^^{ 2 }; }
static_assert((a % two!()) == 6);               // a , two ! ( )

// In a default member initializer and a default argument.
struct Holder {
  int n = a % 1;
  constexpr int get(int k = (a < a)) const { return n + k; }
};
static_assert(Holder{}.get() == 6);

// Built-in and ordinary operators are untouched; an unannotated operator
// is an ordinary call.
struct B { int v; };
constexpr int operator%(B b, int k) { return b.v % k; }
static_assert(B{7} % 4 == 3 and 7 % 4 == 3);

// Not supported forms.
int e1 = operator%(a, 1);
struct C {
  [[=std::meta::macro_expr(^^count_impl)]] decltype(auto) operator()(int) const;
  [[=std::meta::macro_expr(^^count_impl)]] decltype(auto) operator==(const C&) const;
};
constexpr C c{};
int e2 = c(1);
bool e3 = c != c;                               // rewritten from operator==

// { dg-error "expression macro 'decltype.auto. operator..A, int.' is selected by a c" "" { target *-*-* } 79 }
// { dg-error "expression macro 'decltype.auto. C::operator...int. const' is selected" "" { target *-*-* } 85 }
// { dg-error "expression macro 'decltype.auto. C::operator==.const C.. const' is sel" "" { target *-*-* } 86 }
