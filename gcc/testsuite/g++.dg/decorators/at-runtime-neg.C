// std::meta::at_runtime errors: outside an evaluation that may have effects; errors in the statements are reported at the tokens, with the place of the call
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

constexpr bool b1 = (at_runtime(^^{ }), true);  // { dg-error "'at_runtime' not evaluated from 'consteval' block" }

consteval {
  at_runtime(^^{
    undeclared_thing ();  // { dg-error "'undeclared_thing' was not declared" }
  });  // { dg-message "in code queued by at_runtime here" "" { target *-*-* } .-2 }
}
