// X2 decorators — the expression after @ is a postfix-expression (parenthesize anything else) that is called with one std::meta::info and gives a std::meta::token_sequence; what the call returns must parse where the declaration was
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <string_view>

using seq = std::meta::token_sequence;

consteval seq one(std::meta::info p, seq body) {
  return ^^{ struct \(std::meta::id(identifier_of(p))) { \(body) }; };
}
consteval auto good(std::meta::info p) -> seq { return one(p, ^^{ }); }
consteval std::meta::info returns_info(std::meta::info p) { return p; }
consteval int returns_int(std::meta::info) { return 0; }
consteval std::string_view returns_text(std::meta::info) { return "int v;"; }
consteval auto takes_int(int) -> seq { return ^^{ }; }
consteval auto takes_tokens(seq) -> seq { return ^^{ }; }
consteval auto two_params(std::meta::info, std::meta::info) -> seq { return ^^{ }; }
consteval auto with_default(std::meta::info p, int = 0) -> seq { return one(p, ^^{ }); }
template <int N> consteval auto templ(std::meta::info p) -> seq { return one(p, ^^{ int t[\(N)]; }); }
int variable;
struct Type {};
constexpr auto lambda = [](std::meta::info p) consteval -> seq { return one(p, ^^{ int from_lambda; }); };

@undeclared struct A {};        // { dg-error "not declared" }
@variable struct B {};          // { dg-error "cannot be used as a function" }
@Type struct C {};              // { dg-error "" }
@returns_info struct D0 {};     // { dg-error "could not convert" }
@returns_int struct D1 {};      // { dg-error "could not convert" }
@returns_text struct D2 {};     // { dg-error "could not convert" }  no implicit tokenize
@takes_int struct E0 {};        // { dg-error "cannot convert" }
@takes_tokens struct E1 {};     // { dg-error "could not convert" }
@two_params struct F {};        // { dg-error "too few arguments" }
@good(1) struct G {};           // { dg-error "cannot convert" }
@good @variable struct H {};    // { dg-error "cannot be used as a function" }

// Any expression that can be called with one info: a function, an
// overload set, a template-id, a callable object, a call that returns a
// callable; parenthesized: an address, a conditional.
@templ<2> struct I {};
static_assert(sizeof(I) == 2 * sizeof(int));
@(&good) struct J {};
@(good) struct K {};
@lambda struct M {};
static_assert(sizeof(M::from_lambda) == sizeof(int));
@with_default struct O {};
consteval auto over(std::meta::info p) -> seq { return one(p, ^^{ int from_info; }); }
consteval auto over(int) -> seq { return ^^{ }; }
@over struct P {};
static_assert(sizeof(P::from_info) == sizeof(int));
@(true ? good : good) struct Q {};

// --- The returned tokens are parsed where the declaration was (here at
// namespace scope).  The error is in the literal, with a note "in token
// sequence injected here" at the decorators.
consteval auto statement(std::meta::info) -> seq { return ^^{ return 0; }; }   // { dg-error "expected unqualified-id" }
consteval auto incomplete(std::meta::info) -> seq { return ^^{ int v }; }      // { dg-error "expected" }
consteval auto bad_type(std::meta::info) -> seq { return ^^{ undeclared_type v; }; } // { dg-error "does not name a type" }
@statement struct Q1 {};        // { dg-message "in token sequence injected here" }
@incomplete struct Q4 {};       // { dg-message "in token sequence injected here" }
@bad_type struct Q5 {};         // { dg-message "in token sequence injected here" }

// A namespace is a fine result at namespace scope.
consteval auto ns_decl(std::meta::info) -> seq { return ^^{ namespace made_by_decorator { int x = 1; } }; }
@ns_decl struct Q3 {};
int use_ns = made_by_decorator::x;

// The written declaration must itself be valid: it is parsed first.
@good struct R { undeclared_type v; };          // { dg-error "does not name a type" }
