// Token sequences and macro state of templates in a module interface
// (IMPLEMENTATION_NOTES, "Token sequences and macro state in modules").
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro" }

module;
#include <meta>
export module tokseq;
// { dg-module-cmi tokseq }

export using seq = std::meta::token_sequence;

// Token sequence constants in the CMI: plain tokens, entity and value
// tokens, a default member initializer.
export constexpr seq answer_tokens = ^^{ 6 * 7 };
export constexpr seq typed_tokens = ^^{ constexpr \(^^int) typed_var = \(40) + 2; };
export struct holder { seq ts = ^^{ 1 + 2 }; };

// Literals in the bodies of exported consteval functions (macros).
export consteval seq answer(seq, seq) { return answer_tokens; }
export consteval seq plus1(seq, seq a) { return ^^{ (\(a)) + 1 }; }
export consteval seq from_holder(seq, seq) { return holder{}.ts; }
export consteval seq typed(seq, seq) { return typed_tokens; }

// Raw-token macros with a receiver.
export consteval seq getv(seq r, seq) { return ^^{ \(r).v }; }
export consteval seq decl(seq r, seq a) { return ^^{ int \(a) = \(r).v; }; }

// Waiting macro calls: a rest-of-block region, a call in a trailing
// return type, a call in a default member initializer.
export template <class T> constexpr int waiting(T t) { int k = 1; t.decl!(m); return k + m; }
export template <class T> constexpr auto vof(T t) -> decltype(t.getv!()) { return t.getv!() * 2; }
export template <class T> struct box { T t; int w = t.getv!() + 1; };

// Type-dependent operator expressions: operator sites and marks.
export template <class T> constexpr int twice_inc(T a) { int before = 10; int r = a++ * 2; return r + before; }
export template <class T> struct ops {
  static constexpr int run(T a) { int n = 0; for (int i = 0; i < 2; ++i) { n += a++ * 2; } return n; }
  T a;
  int dm = a++ * 2;	// no mark here: the expansion is one expression
};

// An operator macro of the module.
export struct W { int v; };
consteval seq inc_impl(seq r, seq) { return ^^{ \(r).v + 1 }; }
export [[=std::meta::macro_expr(^^inc_impl)]] decltype(auto) operator++(W, int) = default;
