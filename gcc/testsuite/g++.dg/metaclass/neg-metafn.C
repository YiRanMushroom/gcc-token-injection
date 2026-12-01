// X2 — the parentheses hold constant expressions that are called with one std::meta::info and give a std::meta::token_sequence; what the call returns must parse as a class body
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <string_view>

using seq = std::meta::token_sequence;

consteval auto good(std::meta::info) -> seq { return ^^{ }; }
consteval std::meta::info returns_info(std::meta::info p) { return p; }
consteval int returns_int(std::meta::info) { return 0; }
consteval std::string_view returns_text(std::meta::info) { return "int v;"; }
consteval auto takes_int(int) -> seq { return ^^{ }; }
consteval auto takes_tokens(seq) -> seq { return ^^{ }; }
consteval auto two_params(std::meta::info, std::meta::info) -> seq { return ^^{ }; }
consteval auto with_default(std::meta::info, int = 0) -> seq { return ^^{ }; }
template <int N> consteval auto templ(std::meta::info) -> seq { return ^^{ int t[\(N)]; }; }
int variable;
struct Type {};
constexpr auto lambda = [](std::meta::info) consteval -> seq { return ^^{ int from_lambda; }; };

struct(undeclared) A {};        // { dg-error "not declared" }
struct(variable) B {};          // { dg-error "cannot be used as a function" }
struct(Type) C {};              // { dg-error "" }
struct(returns_info) D0 {};     // { dg-error "could not convert" }
struct(returns_int) D1 {};      // { dg-error "could not convert" }
struct(returns_text) D2 {};     // { dg-error "could not convert" }  no implicit tokenize
struct(takes_int) E0 {};        // { dg-error "cannot convert" }
struct(takes_tokens) E1 {};     // { dg-error "could not convert" }
struct(two_params) F {};        // { dg-error "too few arguments" }
struct(good(1)) G {};           // { dg-error "cannot convert" }
struct(good, variable) H {};    // { dg-error "cannot be used as a function" }  every element of a chain is checked

// Any expression that can be called with one info: a function, an
// overload set, a template-id, an address, a parenthesized name, a callable
// object.
struct(templ<2>) I {};
static_assert(sizeof(I) == 2 * sizeof(int));
struct(&good) J {};
struct((good)) K {};
struct(lambda) M {};
static_assert(sizeof(M::from_lambda) == sizeof(int));
struct(with_default) O {};
consteval auto over(std::meta::info) -> seq { return ^^{ int from_info; }; }
consteval auto over(int) -> seq { return ^^{ int from_int; }; }
struct(over) P {};
static_assert(sizeof(P::from_info) == sizeof(int));
struct(true ? good : good) Q {};

// --- The returned tokens must be a class body (member-specification).
// The error is in the literal, with a note "in token sequence injected
// here" at the class.
consteval auto statement(std::meta::info) -> seq { return ^^{ return 0; }; }   // { dg-error "expected unqualified-id" }
consteval auto ns_decl(std::meta::info) -> seq { return ^^{ namespace n { } }; } // { dg-error "expected unqualified-id" }
consteval auto incomplete(std::meta::info) -> seq { return ^^{ int v }; }      // { dg-error "expected ';'" }
consteval auto bad_type(std::meta::info) -> seq { return ^^{ undeclared_type v; }; } // { dg-error "does not name a type" }
struct(statement) Q1 {};        // { dg-message "in token sequence injected here" }
struct(ns_decl) Q3 {};          // { dg-message "in token sequence injected here" }
struct(incomplete) Q4 {};       // { dg-message "in token sequence injected here" }
struct(bad_type) Q5 {};         // { dg-message "in token sequence injected here" }

// The written body must itself be a valid class body: it is parsed first.
struct(good) R { undeclared_type v; };          // { dg-error "does not name a type" }
