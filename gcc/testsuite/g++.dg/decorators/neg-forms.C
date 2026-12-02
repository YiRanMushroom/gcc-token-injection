// X2 decorators — what may follow @E in round 1: class definitions and declarations, functions, alias-declarations; class templates only with the decorator after the template-head; everything else is an error
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

using seq = std::meta::token_sequence;

consteval auto same(std::meta::info p) -> seq { return declaration_tokens_of(p); }
consteval auto one_int(std::meta::info p) -> seq {
  return ^^{ struct \(std::meta::id(identifier_of(p))) { int v; }; };
}

// A class may be only declared (on_definition waits for its definition).
@same struct Fwd;
struct Fwd { int f; };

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
// template itself is transformed once (round 3, exit-template-whole.C).
template <class T>
@one_int struct Tmpl { T w; };
static_assert(sizeof(Tmpl<char>) == sizeof(int));
@one_int template <class T> struct Whole { };   // one_int returns a class that is not a template
Whole<int> whole;                               // { dg-error "is not a template" }

// Explicit and partial specializations are not supported.
template <class T> struct Primary { };
template <>
@one_int struct Primary<int> { };               // { dg-error "unqualified identifier" }
template <class T>
@one_int struct Primary<T*> { };                // { dg-error "unqualified identifier" }

// Supported since round 2: variables, function and variable templates
// with the decorator after the template-head (exit-variable.C,
// exit-fn-template.C, exit-var-template.C).
@same int variable = 1;
// Not implemented.
@same enum En { a };                            // { dg-error "decorators on enumerations are not implemented yet" }
@same namespace NS { }                          // { dg-error "decorators on namespaces are not implemented yet" }
template <class T>
@same void fn_template(T);
template <class T>
@same constexpr T var_template = T();
@same template <class T> concept C = true;      // the whole template, re-emitted
@same static_assert(true);                      // { dg-error "must be followed by a declaration" }

// Templated entities: a nested class of a class template, a local class of a
// function template.
template <class T> struct Enclosing {
  @one_int struct Member { };                   // { dg-error "decorators on this member of a class template are not implemented yet" }
};
template <class T>
T in_template(T t) {
  @one_int struct Local { };                    // { dg-message "sorry, unimplemented" }
  return t;
}

// At block scope classes and variables, not aliases.
void block() {
  @same int x = 1;
  @same using I = int;                          // { dg-error "at block scope are not implemented yet" }
}

// Unnamed and qualified classes.
@same struct { int w; } anonymous;              // { dg-error "a decorated class must be named" }
struct Outer { struct Nested; };
@same struct Outer::Nested { };                 // { dg-error "" }
