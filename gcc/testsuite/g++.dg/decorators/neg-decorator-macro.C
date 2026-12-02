// Decorator macros: errors.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }
// { dg-prune-output "in expansion of macro" }
// { dg-prune-output "skipping" }

#include <meta>

using seq = std::meta::token_sequence;
using info = std::meta::info;

consteval seq same(info p) { return declaration_tokens_of(p); }

// Decorator macro signatures and other functions in one overload set.
consteval seq mixed(seq, info) { return ^^{ }; }
consteval seq mixed(info p) { return declaration_tokens_of(p); }
@mixed{} int x1; // { dg-error "names decorator macros and other functions" }

// ! after a name that is not a decorator macro.
@same!{} int x2; // { dg-error "is not a decorator macro" }

// An expansion that expands to itself.
consteval seq again(seq, info) { return ^^{ @again }; }
@again int x3;
// { dg-error "decorator macros nested more than 256 deep" "" { target *-*-* } 23 }

// An expansion with something else than decorators and attributes.
consteval seq junk(seq, info) { return ^^{ int }; }
@junk int x4;
// { dg-error "may contain only decorators and attributes" "" { target *-*-* } 28 }

// A void decorator is an error (there are no void decorators).
consteval void v(info) { }
@same @v int x5; // { dg-error "a decorator must return 'std::meta::decorator_result'" }
