// X2 decorators round 2 — errors for function and variable templates and void decorators
// { dg-do compile }
// { dg-skip-if "needs std::meta::remove (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>
#include <string_view>

using seq = std::meta::token_sequence;

consteval std::string_view name_of(std::meta::info f) {
  return has_template_arguments(f) ? identifier_of(template_of(f)) : identifier_of(f);
}

struct no_match { };
consteval seq unusable(std::meta::info f) {
  return ^^{ void \(std::meta::id(name_of(f)))(no_match); };
}

// Every candidate discarded: the diagnostic names them.
template <class T>
@unusable T only(T x) { return x; }             // { dg-message "candidate 'T only\\(T\\) \\\[with T = int\\\]' discarded" }
int a = only(1);                                // { dg-error "the remaining candidates were discarded after their decorators transformed them" }

// Address of a specialization whose transformed form has another type.
consteval seq by_ref(std::meta::info f) {
  return ^^{ \(return_type_of(f)) \(std::meta::id(name_of(f)))(const \(type_of(parameters_of(f)[0]))& x) { return x; } };
}
template <class T>
@by_ref T ident(T x) { return x; }
int ok = ident(2);
int (*p)(int) = &ident<int>;                    // { dg-error "has no function of type" }
template long ident<long>(long);                // { dg-error "has no function of type" }

// A variable template whose transformed form is not a variable.
consteval seq to_function(std::meta::info v) {
  return ^^{ int \(std::meta::id(identifier_of(template_of(v))))(); };
}
template <class T>
@to_function constexpr T value = T();
int b = value<int>;                             // { dg-error "the transformed form of .* is not a variable" }

// The result must declare the name.
consteval seq other_name(std::meta::info) { return ^^{ int unrelated(int); }; }
template <class T>
@other_name T named(T x) { return x; }          // { dg-error "does not declare 'named'" }
int c = named(1);                               // { dg-error "discarded" }

// A decorator before the template-head gets the template itself: by_ref
// asks for its return type, which a template does not have.
@by_ref template <class T> T whole(T x) { return x; }   // { dg-error "uncaught exception" }

// Member templates are supported (round 3, exit-member-template.C).
struct S {
  template <class T>
  @by_ref T member(T x) { return x; }
};

// A void decorator that throws: reported at the decorator.
consteval void refuse_fin(std::meta::info) { throw "refused"; }
consteval std::meta::decorator_result refuse(std::meta::info) { return std::meta::on_finalize(^^refuse_fin); }
@refuse int refused_variable = 1;               // { dg-error "uncaught exception" }
// { dg-prune-output "in token sequence injected here" }
