// std::meta::deannotate errors: outside an evaluation that may have effects, a first argument that is not an annotatable entity, a second argument that is not a value
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

struct tag { int v; };
struct U { };

constexpr bool b1 = (deannotate(^^U, reflect_constant(tag{1})), true);  // { dg-error "'deannotate' not evaluated from 'consteval' block" }
consteval { deannotate(^^int, reflect_constant(tag{1})); }  // { dg-error "first argument of 'deannotate' does not represent a class, enumeration" }
consteval { deannotate(^^U, ^^int); }  // { dg-error "second argument of 'deannotate' does not represent a value" }
