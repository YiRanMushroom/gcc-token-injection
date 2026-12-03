// std::meta::remove errors.  It removes only annotations, and only of the entity whose decorator is running: a member, a namespace-scope function or variable, the class itself get the error that points to discard and replace (also from the entity's own decorator); a member of a complete class, a base class relationship, a namespace, an enumerator, a value and the null reflection are refused; an annotation removed twice; remove outside an evaluation that may have effects.
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-injection -fmetaclass" }

#include <meta>

using namespace std::meta;

struct A { int x; };  // { dg-message "'A::x' declared here" }

struct B : A
{
  int b;  // { dg-message "'B::b' declared here" }
  enum E { e1 };
  consteval { remove (^^std::meta); }  // { dg-error "a namespace cannot be removed" }
  consteval { remove (^^e1); }  // { dg-error "an enumerator cannot be removed" }
  consteval { remove (reflect_constant (3)); }  // { dg-error "needs a reflection of an annotation" }
  consteval { remove (info ()); }  // { dg-error "cannot remove a null reflection" }
  consteval { remove (^^b); }  // { dg-error "'std::meta::remove' removes only annotations; to remove 'B::b' use 'return discard\\(\\);' or 'replace' in a decorator of its declaration" }
  consteval { remove (^^A::x); }  // { dg-error "removes only annotations; to remove 'A::x'" }
};

struct B2 : A { };
consteval { remove (bases_of (^^B2, access_context::unchecked ())[0]); }  // { dg-error "a direct base class relationship cannot be removed" }

void ns_fn (int);  // { dg-message "declared here" }
consteval { remove (^^ns_fn); }  // { dg-error "removes only annotations; to remove 'void ns_fn\\(int\\)'" }

// Even the entity's own decorator.
consteval decorator_result self (info e) { remove (e); return keep (); }  // { dg-error "removes only annotations; to remove 'struct S'" }
@self struct S { };  // { dg-message "'struct S' declared here" }

struct C
{
  int m;
  static constexpr bool b = (remove (^^m), true);  // { dg-error "'remove' not evaluated from 'consteval' block" }
};

struct tag { int v; };
consteval decorator_result twice (info e)
{
  info a = annotations_of (e)[0];
  remove (a);  // { dg-message "removed here" }
  remove (a);  // { dg-error "the annotation was already removed" }
  return keep ();
}
@twice struct [[=tag{1}]] D { };

// { dg-prune-output "in 'constexpr' expansion" }
