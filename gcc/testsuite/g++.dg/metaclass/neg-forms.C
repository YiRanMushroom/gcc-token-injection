// X2 — `class(metafn) Name;` is an error (an ordinary forward declaration is the way); shapes that are rejected, and some that are accepted
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

consteval auto keep(std::meta::info) -> std::meta::token_sequence { return ^^{ int v; }; }

class(keep) Fwd;                                // { dg-error "must be followed by a class definition" }

// An ordinary forward declaration before and after is fine: Name is one
// real class.
struct Later;
Later* early_ptr = nullptr;
struct(keep) Later { };
struct Later;
static_assert(std::is_same_v<decltype(*early_ptr), Later&>);
static_assert(sizeof(Later) == sizeof(int));

// The class-key of the forward declaration follows the usual rules.
class Mixed;
struct(keep) Mixed { };                         // fine, as for ordinary classes

// Defined twice.
struct(keep) Twice { };
struct(keep) Twice { };                         // { dg-error "redefinition" }
// { dg-message "in token sequence injected here" "" { target *-*-* } .-1 }
struct Plain { };
struct(keep) Plain { };                         // { dg-error "redefinition" }
// { dg-message "in token sequence injected here" "" { target *-*-* } .-1 }

// A primary class template is supported (template.C); explicit and partial
// specializations are not.
template <class T>
struct(keep) Tmpl { T w; };
static_assert(sizeof(Tmpl<char>) == sizeof(int));
template <class T> struct Primary { };
template <>
struct(keep) Primary<int> { };                  // { dg-error "unqualified identifier" }
template <class T>
struct(keep) Primary<T*> { };                   // { dg-error "unqualified identifier" }
// Other templated entities: a member class of a class template.
template <class T> struct Enclosing {
  struct(keep) Member { };                      // { dg-message "sorry, unimplemented" }
};

// Unnamed classes, enums and qualified names are rejected; unions are
// accepted.
struct(keep) { int w; } anonymous;              // { dg-error "unqualified identifier" }
union(keep) Un { int w; };
static_assert(std::is_union_v<Un> and sizeof(Un) == sizeof(int));
enum(keep) En { a };                            // { dg-error "" }
struct Outer { struct Nested; };
struct(keep) Outer::Nested { };                 // { dg-error "unqualified identifier" }

// Elaborated-type-specifier position is not a definition.
struct Existing { };
struct(keep) Existing* ptr;                     // { dg-error "must be followed by a class definition" }
void take(struct(keep) Existing&);              // { dg-error "" }

// A local class in a function template is a templated entity too.
consteval auto with_next(std::meta::info) -> std::meta::token_sequence { return ^^{ int v = 41; }; }
template <class T>
T in_template(T t) {
  struct(with_next) Local { int v; };           // { dg-message "sorry, unimplemented" }
  return t;
}
