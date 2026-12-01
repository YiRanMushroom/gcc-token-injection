// P4380R1 §3.4, project form (macro_expr) — macro_expr on a binary operator declaration: short-circuiting `or` / `and` for a user type; the call site writes the operator, no `!`
// PROJECT DESIGN (milestones-r1.md M8, operator form).  The paper's version
// is an operator macro, `__macro operator or(...)`.
// DECISION NEEDED: operand passing for the operator form — receiver empty, args = the operands' tokens joined by commas.
// The coordinator's default.  So `a or b` gives args `a , b`; the impl splits
// with split_commas.  An operand containing a top-level comma cannot occur
// (it would need parentheses), but one containing `<` `,` `>` can
// (basic.C has the same question for calls).
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

struct Bool {
  bool b;
  constexpr explicit operator bool() const { return b; }
};

consteval auto or_impl(seq receiver, seq args) -> seq {
  if (not receiver.empty()) throw "operator form passes no receiver";
  auto p = std::meta::split_commas(args);
  return ^^{ (static_cast<bool>(\(p[0])) ? ::Bool{true} : ::Bool{static_cast<bool>(\(p[1]))}) };
}
consteval auto and_impl(seq, seq args) -> seq {
  auto p = std::meta::split_commas(args);
  return ^^{ (static_cast<bool>(\(p[0])) ? ::Bool{static_cast<bool>(\(p[1]))} : ::Bool{false}) };
}

[[=std::meta::macro_expr(^^or_impl)]]  decltype(auto) operator or(Bool, Bool);
[[=std::meta::macro_expr(^^and_impl)]] decltype(auto) operator and(Bool, Bool);

int calls = 0;
Bool touch(bool v) { ++calls; return Bool{v}; }

// Compile time.
constexpr Bool t{true}, f{false};
static_assert((t or f).b and not (f and t).b);
static_assert(std::same_as<decltype(t or f), Bool>);

int main() {
  // The right operand is not evaluated when the left decides.
  Bool r1 = touch(true) or touch(false);
  if (not r1.b or calls != 1) __builtin_abort();
  calls = 0;
  Bool r2 = touch(false) or touch(true);
  if (not r2.b or calls != 2) __builtin_abort();
  calls = 0;
  Bool r3 = touch(false) and touch(true);
  if (r3.b or calls != 1) __builtin_abort();
  calls = 0;
  // The expansion is one expression: precedence of the surrounding
  // expression is that of the written operators.
  Bool r4 = touch(true) or touch(false) and touch(false);    // true or (false and false)
  if (not r4.b or calls != 1) __builtin_abort();
  // Built-in operands are untouched.
  if (not (true or false)) __builtin_abort();
}

// The function-call spelling operator or(a, b) is an error:
// macro-expr-operator-forms.C.
