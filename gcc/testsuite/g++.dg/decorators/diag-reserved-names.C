// Diagnostics show user-visible names, not the reserved scopes and names
// of prototypes and transformed forms; a transformed form that is an
// expression macro is named as the reason of the discard; an error in a
// macro declared by a decorator points at the decorator (combination test
// round 2).
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass -freflection -ftoken-injection -fproc-macro" }
// { dg-prune-output "in token sequence injected here" }

#include <meta>

using seq = std::meta::token_sequence;
consteval seq same(std::meta::info p) { return declaration_tokens_of(p); }
consteval seq depr(std::meta::info p) { return ^^{ [[deprecated]] \(declaration_tokens_of(p)) }; }

struct A { int v = 4; };

struct C {
  template <class T> @depr int h(T t) const { return t; } // { dg-message "declared here" }
};
int u1 = C{}.h(1); // { dg-warning "'int C::h<int>\\(T\\) const \\\[with T = int\\\]' is deprecated" }
// { dg-bogus "__decorated_" "" { target *-*-* } .-1 }

// The transformed form is template code: an error in its body is one of
// the instantiation, as in the template.
template <class T> @same int k(T t) { return t.nope; } // { dg-error "'struct A' has no member named 'nope'" }
// { dg-bogus "__details_metafunction_generated" "" { target *-*-* } .-1 }
int u2 = k(A{}); // { dg-message "required from here" }

consteval seq twice_impl(seq, seq a) { return ^^{ ((\(a)) * 2) }; }
consteval seq to_macro(std::meta::info f) {
  return ^^{ [[=std::meta::macro_expr(^^twice_impl)]] decltype(auto) dbl(\(type_of(parameters_of(f)[0]))) = default; }; // { dg-message "the expression macro" }
}
template <class T> @to_macro constexpr T dbl(T x) { return x + x; } // { dg-message "its transformed form is an expression macro" }
constexpr int m1 = dbl(1 + 2); // { dg-error "no matching function" }

consteval seq gen(std::meta::info f) {
  return ^^{
    \(declaration_tokens_of(f))
    consteval seq \(std::meta::id("m_", identifier_of(f)))(seq, seq a) { return ^^{ \^(f)(\(a), undeclared_name) }; } // { dg-error "'undeclared_name' was not declared" }
  };
}
@gen int g3(int); // { dg-message "macro 'm_g3' was declared by the result of the decorators here" }
int use3 = m_g3!(1); // { dg-message "in expansion of macro 'm_g3'" }
