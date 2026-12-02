// P4380R1 §3.4, project form (macro_expr) — macro_expr on operator[]: `elems[0]` on a tuple-like type expands to std::get<0>(elems)
// PROJECT DESIGN (milestones-r1.md M8, operator form).  The paper's version
// is an operator macro taking the index as a constant-expression parameter.
// Operand passing (user decision 2026-12-01): like a.f!(b), the left (or only)
// operand's tokens are the receiver and the right operand's tokens are args.
// For `obj[i]`: receiver `obj`, args `i`; for `obj[i, j]`: args `i , j`.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <concepts>
#include <cstddef>
#include <meta>
#include <string>
#include <tuple>

using seq = std::meta::token_sequence;

consteval auto index_impl(seq receiver, seq args) -> seq {
  if (std::meta::split_commas(args).size() != 1) throw "one index expected";
  return ^^{ std::get<\(args)>((\(receiver)).elems) };
}

template <class... Ts>
struct Tuple {
  std::tuple<Ts...> elems;
  [[=std::meta::macro_expr(^^index_impl)]]
  friend decltype(auto) operator[](const Tuple&, std::size_t) = default;
  [[=std::meta::macro_expr(^^index_impl)]]
  friend decltype(auto) operator[](Tuple&, std::size_t) = default;
};

constexpr Tuple<int, char, long> t{{1, 'c', 3L}};
static_assert(t[0] == 1 and t[1] == 'c' and t[2] == 3L);
static_assert(std::same_as<decltype(t[0]), const int&>);
static_assert(std::same_as<decltype(t[1]), const char&>);
static_assert(t[1 + 1] == 3L);                  // any constant expression: the tokens land in < >

void use(Tuple<int, std::string>& u) {
  u[0] = 5;                                     // lvalue of the element type
  u[1] = "text";
  static_assert(std::same_as<decltype(u[1]), std::string&>);
}

// The index must be usable where the expansion puts it (an index out of
// range, or one whose tokens contain `>`, fails inside std::get<...>: the
// impl's problem, it can check or parenthesise).
void neg(int i) {
  auto x = t[i];                                // not a constant expression in std::get<i>
}
constexpr auto e3 = t[0, 1];                    // no operator[] with two indices

// { dg-message "in expansion of macro 'operator..'" "" { target *-*-* } 48 }
// { dg-error "no matching function for call to 'get<i>.const std::tuple<int, char, l" "" { target *-*-* } 20 }
// { dg-error "'i' is not a constant expression" "" { target *-*-* } 20 }
// { dg-error "type.value mismatch at argument 1 in template parameter list for 'temp" "" { target *-*-* } 20 }
// { dg-error "no match for call to 'const Tuple<int, char, long int>::operator.. .in" "" { target *-*-* } 50 }
// { dg-error "uncaught exception '.const char...one index expected.'" "" { target *-*-* } 50 }
