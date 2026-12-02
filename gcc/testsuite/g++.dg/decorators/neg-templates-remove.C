// Errors for function and variable templates whose decorators replace them
// (ported from the prototype model's transformed forms): a decorator before
// the template-head removes the template at its first declaration and
// declares another one with define_outside; uses that only the old one
// matched fail.  A specialization cannot be removed; a decorator that
// throws is reported at the decorator.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

struct no_match { };
consteval decorator_result unusable(info f) {
  remove(f);
  return define_outside(^^{ void \id(identifier_of(f))(no_match); });
}

// The only candidate left does not take an int.
@unusable template <class T> T only(T x) { return x; }
int a = only(1);                                // { dg-error "could not convert '1' from 'int' to 'no_match'" }

// Address of a specialization of a replacement with another type.
consteval decorator_result by_ref(info f) {
  remove(f);
  return define_outside(^^{
    template <class T> T \id(identifier_of(f))(const T& x) { return x; }
  });
}
@by_ref template <class T> T ident(T x) { return x; }
int ok = ident(2);
int (*p)(int) = &ident<int>;                    // { dg-error "no matches converting function" }
template long ident<long>(long);                // { dg-error "does not match any template declaration" }

// A variable template replaced by a function.
consteval decorator_result to_function(info v) {
  remove(v);
  return define_outside(^^{ int \id(identifier_of(v))(); });
}
@to_function template <class T> constexpr T value = T();
int b = value<int>;                             // { dg-error "expected '\\(' after template-argument-list" }
// { dg-error "invalid conversion from 'int \\(\\*\\)\\(\\)' to 'int'" "" { target *-*-* } .-1 }

// The replacement declares another name: the old one is gone.
consteval decorator_result other_name(info f) {
  remove(f);
  return define_outside(^^{ int unrelated(int); });
}
@other_name template <class T> T named(T x) { return x; }
int c = named(1);                               // { dg-error "'named' was not declared in this scope" }

// A decorator before the template-head gets the template itself:
// return_type_of throws for a template.
consteval decorator_result ret(info f) {
  (void) return_type_of(f);
  return keep();
}
@ret template <class T> T whole(T x) { return x; }   // { dg-error "uncaught exception" }

// After the template-head the decorators run on each specialization when
// it is first used: a specialization cannot be removed.
consteval decorator_result drop(info f) {
  remove(f);                                    // { dg-error "cannot remove 'T spec\\(T\\) \\\[with T = int\\\]': a template specialization cannot be removed" }
  return keep();
}
template <class T>
@drop T spec(T x) { return x; }
int d = spec(1);

// A decorator metafunction that throws: reported at the decorator.
consteval void refuse_fin(info) { throw "refused"; }
consteval decorator_result refuse(info) { return on_finalize(^^refuse_fin); }
@refuse int refused_variable = 1;               // { dg-error "uncaught exception" }
// { dg-prune-output "in token sequence injected here" }
