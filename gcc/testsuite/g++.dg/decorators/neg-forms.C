// X2 decorators on the open entity — what may follow @E: class definitions and declarations (also unnamed, qualified, specializations), functions, variables, alias-declarations, templates, namespaces; enumerations and non-declarations are errors
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

using result = std::meta::decorator_result;

consteval result same(std::meta::info) { return std::meta::keep(); }
consteval result one_int(std::meta::info) { return std::meta::add_members(^^{ int v; }); }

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

// Defined twice: the written declaration is the real one, the error is
// there.
@one_int struct Twice { };
@one_int struct Twice { };                      // { dg-error "redefinition" }

// Unions are classes.
@same union Un { int w; float f; };
static_assert(std::is_union_v<Un>);

// Position of @ around a template-head (user decision 2026-12-02):
// after it, each specialization (template.C); before it, the template
// itself, once (exit-template-whole.C): members added to the template are
// in every specialization.
template <class T>
@one_int struct Tmpl { T w; };
static_assert(sizeof(Tmpl<int>) == 2 * sizeof(int));
@one_int template <class T> struct Whole { };
static_assert(sizeof(Whole<int>) == sizeof(int));

// Explicit specializations are class definitions too; decorators on a
// partial specialization are not supported yet (partial-spec-neg.C).
template <class T> struct Primary { };
template <>
@one_int struct Primary<int> { };
template <class T>
@one_int struct Primary<T*> { };		// { dg-error "decorators on a partial specialization are not supported yet" }
static_assert(sizeof(Primary<int>) == sizeof(int));

// Variables, function and variable templates with the decorator after the
// template-head (exit-variable.C, exit-fn-template.C, exit-var-template.C),
// a concept with the decorator before the template-head.
@same int variable = 1;
template <class T>
@same void fn_template(T);
template <class T>
@same constexpr T var_template = T();
@same template <class T> concept C = true;
@same namespace NS { }                          // namespaces: since module-reflect
// Not implemented.
@same enum En { a };                            // { dg-error "(decorators on enumerations are not implemented yet|must be followed by a declaration)" }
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
  @one_int struct L { };
  static_assert(sizeof(L) == sizeof(int));
  @same using I = int;                          // { dg-error "at block scope are not implemented yet" }
}

// Unnamed and qualified classes: the decorators run on the class being
// defined.
@one_int struct { int w; } anonymous;
static_assert(sizeof(anonymous) == 2 * sizeof(int));
struct Outer { struct Nested; };
@one_int struct Outer::Nested { };
static_assert(sizeof(Outer::Nested) == sizeof(int));
