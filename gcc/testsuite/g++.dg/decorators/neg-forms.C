// X2 decorators — what may follow @E in round 1: class definitions, functions, alias-declarations; class templates only with the decorator after the template-head; everything else is an error
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

using seq = std::meta::token_sequence;

consteval auto same(std::meta::info p) -> seq { return declaration_tokens_of(p); }
consteval auto one_int(std::meta::info p) -> seq {
  return ^^{ struct \(std::meta::id(identifier_of(p))) { int v; }; };
}

// A class must be defined.
@same struct Fwd;                               // { dg-error "a decorated class must be defined" }

// An ordinary forward declaration before and after is fine.
struct Later;
Later* early_ptr = nullptr;
@one_int struct Later { };
struct Later;
static_assert(std::is_same_v<decltype(*early_ptr), Later&>);
static_assert(sizeof(Later) == sizeof(int));

// Defined twice: the error is in the result, with the note at the decorator.
@one_int struct Twice { };
@one_int struct Twice { };                      // { dg-message "in token sequence injected here" }
// { dg-error "redefinition" "" { target *-*-* } 12 }

// Unions are classes.
@same union Un { int w; float f; };
static_assert(std::is_union_v<Un>);

// Position of @ around a template-head (user decision 2026-12-02):
// after it, each instantiation is transformed (template.C); before it, the
// template itself would be transformed: reserved.
template <class T>
@one_int struct Tmpl { T w; };
static_assert(sizeof(Tmpl<char>) == sizeof(int));
@one_int template <class T> struct Whole { };   // { dg-error "decorators that transform a template are not implemented yet" }
Whole<int> whole;                               // the template is declared as written

// Explicit and partial specializations are not supported.
template <class T> struct Primary { };
template <>
@one_int struct Primary<int> { };               // { dg-error "unqualified identifier" }
template <class T>
@one_int struct Primary<T*> { };                // { dg-error "unqualified identifier" }

// Not in round 1.
@same int variable = 1;                         // { dg-error "decorators on variables are not implemented yet" }
@same enum En { a };                            // { dg-error "decorators on enumerations are not implemented yet" }
@same namespace NS { }                          // { dg-error "decorators on namespaces are not implemented yet" }
template <class T>
@same void fn_template(T);                      // { dg-error "decorators on templates other than class templates" }
template <class T>
@same constexpr T var_template = T();           // { dg-error "decorators on templates other than class templates" }
@same template <class T> concept C = true;      // { dg-error "decorators that transform a template" }
@same static_assert(true);                      // { dg-error "must be followed by a declaration" }

// Templated entities: a member of a class template, a local class of a
// function template.
template <class T> struct Enclosing {
  @one_int struct Member { };                   // { dg-message "sorry, unimplemented" }
};
template <class T>
T in_template(T t) {
  @one_int struct Local { };                    // { dg-message "sorry, unimplemented" }
  return t;
}

// At block scope only classes.
void block() {
  @same int x = 1;                              // { dg-error "at block scope are not implemented yet" }
  @same using I = int;                          // { dg-error "at block scope are not implemented yet" }
}

// Unnamed and qualified classes.
@same struct { int w; } anonymous;              // { dg-error "a decorated class must be named" }
struct Outer { struct Nested; };
@same struct Outer::Nested { };                 // { dg-error "" }
