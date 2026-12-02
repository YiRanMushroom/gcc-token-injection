// Deferred class completion: add_base on a complete class is an error with
// a note where the class was required to be complete.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
using namespace std::meta;

struct Base { int b; };
struct S { int s; };
S s;					// { dg-message "'S' was required to be complete here" }
consteval { add_base (^^S, ^^Base); }	// { dg-error "cannot add a base to 'S': class is already complete" }
