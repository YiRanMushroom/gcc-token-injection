// std::meta::remove errors: a member of a class that is already complete (with a note where it was completed, also for a specialization), a base class relationship, a namespace, a class that is not a member, an enumerator, a value, the null reflection, a member removed before, an annotation removed before, a nested class that is being defined, a member of an anonymous union, a namespace-scope function (outside its own decorators), and remove outside an evaluation that may have effects.
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-injection" }

#include <meta>

using namespace std::meta;

struct A { int x; };

// Deferred class completion: A is completed where B derives from it.
struct B : A  // { dg-message "'A' completed here" }
{
  int b;
  int c;
  enum E { e1 };
  union { int u1; long u2; };
  consteval { remove (^^std::meta); }  // { dg-error "a namespace cannot be removed" }
  consteval { remove (^^B); }  // { dg-error "'struct B' is not a member of a class and cannot be removed" }
  consteval { remove (^^A::x); }  // { dg-error "cannot remove a member of a class that is already complete" }
  consteval { remove (^^e1); }  // { dg-error "an enumerator cannot be removed" }
  consteval { remove (reflect_constant (3)); }  // { dg-error "needs a reflection of an annotation or of a member of a class" }
  consteval { remove (info ()); }  // { dg-error "cannot remove a null reflection" }
  consteval { remove (^^u1); }  // { dg-error "a member of an anonymous union or struct cannot be removed" }
  static constexpr info rb = ^^b;
  consteval { remove (rb); }  // { dg-message "removed here" }
  consteval { remove (rb); }  // { dg-error "'B::b' was already removed from 'B'" }
  struct I
  {
    consteval { remove (^^I); }  // { dg-error "cannot remove 'B::I' while it is being defined" }
  };
};

struct B2 : A { };
consteval { remove (bases_of (^^B2, access_context::unchecked ())[0]); }  // { dg-error "a direct base class relationship cannot be removed" }
consteval { remove (^^B::c); }  // { dg-error "cannot remove a member of a class that is already complete" }
// { dg-message "'B' completed here" "" { target *-*-* } .-1 }

template <class T> struct Tmpl { T t; };
Tmpl<int> ti;  // { dg-message "'Tmpl<int>' completed here" }
consteval { remove (^^Tmpl<int>::t); }  // { dg-error "cannot remove a member of a class that is already complete" }

void ns_fn (int);
consteval { remove (^^ns_fn); }  // { dg-error "cannot remove 'void ns_fn\\(int\\)' here: a namespace-scope function can only be removed by its own decorators" }
int ns_var;
consteval { remove (^^ns_var); }  // { dg-error "cannot remove 'ns_var' here: a namespace-scope variable can only be removed by its own decorators" }

struct C
{
  int m;
  static constexpr bool b = (remove (^^m), true);  // { dg-error "'remove' not evaluated from 'consteval' block" }
};

struct tag { int v; };
struct [[=tag{1}]] D { };
constexpr info d0 = annotations_of (^^D)[0];
consteval { remove (d0); }  // { dg-message "removed here" }
consteval { remove (d0); }  // { dg-error "the annotation was already removed" }
