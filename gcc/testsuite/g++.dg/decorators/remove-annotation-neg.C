// std::meta::remove of annotations, errors (ported from deannotate-neg.C):
// outside an evaluation that may have effects, a reflection that is neither
// an annotation nor a member of a class, a value.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

struct tag { int v; };
struct [[=tag{1}]] U { };

constexpr bool b1 = (remove(annotations_of(^^U)[0]), true);  // { dg-error "'remove' not evaluated from 'consteval' block" }
consteval { remove(^^int); }  // { dg-error "needs a reflection of an annotation or of a member of a class" }
consteval { remove(reflect_constant(tag{1})); }  // { dg-error "needs a reflection of an annotation or of a member of a class" }
