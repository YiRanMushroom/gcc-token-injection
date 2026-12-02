// Decorator grammar: forms that must be parenthesized.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using seq = std::meta::token_sequence;
namespace ns { consteval seq same(std::meta::info p) { return declaration_tokens_of(p); } }
struct Holder { static consteval seq b(std::meta::info p) { return declaration_tokens_of(p); } };
constexpr Holder a{};
consteval seq same(std::meta::info p) { return declaration_tokens_of(p); }
consteval auto f() { return same; }
struct T { };

@a.b int x1; // { dg-error "a decorator is a name, possibly qualified" }
@same + 1 int x2; // { dg-error "a decorator is a name, possibly qualified" }
@f()() int x3; // { dg-error "a decorator is a name, possibly qualified" }
@ns::same ::T x4(); // { dg-error "after .@., .::. continues the qualified name" }
// { dg-message "follows a parenthesized decorator" "" { target *-*-* } .-1 }
@1 int x5; // { dg-error "expected a name or '\\(' after '@'" }
struct D { consteval seq operator()(std::meta::info p) const { return declaration_tokens_of(p); } };
@D{}{} int x6; // { dg-error "a decorator is a name, possibly qualified" }
@D{}() int x7; // { dg-error "a decorator is a name, possibly qualified" }
@f(){} int x8; // { dg-error "a decorator is a name, possibly qualified" }
@(a.b) int ok1;
@(D{}) int ok4;
@(f()) int ok2;
@(ns::same) ::T ok3();
