// Linkage of added member functions: an added function that is used must
// be defined in the translation unit (internal linkage); an out-of-class
// definition later in the translation unit is fine.  An added function
// this translation unit does not use is not emitted and draws no
// "defined but not used" warning.  A duplicate in one translation unit is
// the usual redeclaration error.
// { dg-do link { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -Wall -Wunused-function" }

#include <meta>

struct S {
  int x = 1;
  consteval {
    std::meta::queue_injection (^^{
      int declared_only () const;	// { dg-warning "used but never defined" }
      // { dg-message "has internal linkage" "" { target *-*-* } .-1 }
      int defined_later () const;
      int unused_inline () const { return 3; }
      int unused_outside () const;
    });
  }
};

int S::defined_later () const { return x + 1; }
int S::unused_outside () const { return 4; }

int
main ()
{
  S s;
  return s.defined_later () - 2 + s.declared_only ();
}

// { dg-prune-output "undefined reference" }
// { dg-prune-output "ld returned" }
