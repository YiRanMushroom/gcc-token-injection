// add_base on a complete class is an error with a note that the class is
// complete since its definition.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
using namespace std::meta;

struct Base { int b; };
struct S { int s; };			// { dg-message "'S' is complete since its definition" }
consteval { add_base (^^S, ^^Base); }	// { dg-error "cannot add a base to 'S': class is already complete" }
