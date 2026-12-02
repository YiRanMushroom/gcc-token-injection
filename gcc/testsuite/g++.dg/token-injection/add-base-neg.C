// add_base / define_base: errors.  The class must be being defined (not complete, not only declared, not a union); the base must be a complete class type that is not final, not the class itself and not already a direct base; add_base is evaluated where queue_injection may be; the initializer starts with ( or {; define_base takes a class type
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
using namespace std::meta;

struct B { };
struct B2 { };
struct Fin final { };
struct Incomplete;
union U { int i; };
template <class T> struct Tmpl { T t; };

struct Done { };
Done done;	// { dg-message "required to be complete here" } (deferred class completion)
struct Declared;

struct S1 {
  consteval { add_base(^^Done, ^^B); }		// { dg-error "cannot add a base to 'Done': class is already complete" }
  consteval { add_base(^^Declared, ^^B); }	// { dg-error "cannot add a base to 'Declared': class is not being defined" }
  consteval { add_base(^^int, ^^B); }		// { dg-error "first argument of 'add_base' does not represent a class" }
  consteval { add_base(^^S1, ^^int); }		// { dg-error "base type 'int' fails to be a struct or class type" }
  consteval { add_base(^^S1, ^^U); }		// { dg-error "base type 'U' fails to be a struct or class type" }
  consteval { add_base(^^S1, ^^Incomplete); }	// { dg-error "invalid use of incomplete type" }
  consteval { add_base(^^S1, ^^Fin); }		// { dg-error "cannot derive from 'final' base 'Fin' in derived type 'S1'" }
  consteval { add_base(^^S1, ^^S1); }		// { dg-error "class 'S1' cannot be a base of itself" }
  consteval { add_base(^^S1, reflect_constant(1)); }	// { dg-error "second argument of 'add_base' is neither a type nor a base description" }
  consteval { add_base(^^S1, ^^B, ^^{ = 1 }); }	// { dg-error "the initializer of a base added by 'add_base' must start with" }
};

struct S2 : B {
  consteval { add_base(^^S2, ^^B); }		// { dg-error "duplicate base type 'B' invalid" }
  consteval { add_base(^^S2, ^^B2); }
  consteval { add_base(^^S2, define_base(^^B2, {.is_virtual = true})); }	// { dg-error "duplicate base type 'B2' invalid" }
};

// A class template specialization is completed (instantiated) on demand.
struct S3 {
  consteval { add_base(^^S3, ^^Tmpl<int>); }
  int f() { return t; }
};

union U2 {
  consteval { add_base(^^U2, ^^B); }		// { dg-error "cannot add a base to the union 'U2'" }
  int i;
};

// Not from a consteval block: a constant expression elsewhere.
struct S4 {
  static constexpr info r = add_base(^^S4, ^^B);	// { dg-error "'add_base' not evaluated from 'consteval' block" }
};
consteval info later() { return add_base(^^S4, ^^B2); }	// { dg-error "'add_base' not evaluated from 'consteval' block" }
static_assert(later() != info{});

// From a member function body: the class is complete there.
struct S5 {
  void f() {
    consteval { add_base(^^S5, ^^B); }		// { dg-error "class is already complete" }
  }
};

constexpr info d1 = define_base(^^int);		// { dg-error "base type 'int' fails to be a struct or class type" }
constexpr info d2 = define_base(reflect_constant(1));	// { dg-error "first argument of 'define_base' does not represent a type" }
constexpr info d3 = define_base(^^B, {.access = access_kind(7)});	// { dg-error "invalid access in 'base_options'" }

// { dg-prune-output "non-constant condition for static assertion" }
