// Annotations survive replacement, but one that a decorator removed with
// std::meta::deannotate does not come back (annotate-extras with
// decorator-grammar): written annotations, annotations added by an earlier
// decorator of the chain, across a redefine; a result that writes the
// annotation again has it.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

struct tag { int v; };

consteval int count(info r, int v) {
  int n = 0;
  for (info a : annotations_of_with_type(r, ^^tag))
    if (extract<tag>(a).v == v)
      ++n;
  return n;
}

// A written annotation, deannotated by the replacing decorator.
consteval decorator_result drop1(info p) {
  deannotate(p, reflect_constant(tag{1}));
  return redefine(^^{ int \(id(identifier_of(p)))() { return 1; } });
}
[[=tag{1}, =tag{9}]] @drop1 int f();
static_assert(count(^^f, 1) == 0 && count(^^f, 9) == 1);

// Added by the first decorator (which redefines now), removed by the
// second on the new prototype.
consteval decorator_result add2(info p) {
  annotate(p, reflect_constant(tag{2}));
  return redefine(^^{ int \(id(identifier_of(p)))() { return 2; } });
}
consteval decorator_result drop2(info p) {
  deannotate(p, reflect_constant(tag{2}));
  return keep();
}
@drop2 @add2 int g();
static_assert(count(^^g, 2) == 0);

// A written annotation removed by the first decorator; the second
// redefines: still gone.
consteval decorator_result drop3(info p) {
  deannotate(p, reflect_constant(tag{3}));
  return keep();
}
consteval decorator_result redef(info p) {
  return redefine(^^{ int \(id(identifier_of(p)))() { return 3; } });
}
[[=tag{3}]] @redef @drop3 int h();
static_assert(count(^^h, 3) == 0);

// Deannotated, but the result writes it again.
consteval decorator_result drop_rewrite(info p) {
  deannotate(p, reflect_constant(tag{4}));
  return redefine(^^{ [[=tag{4}]] int \(id(identifier_of(p)))(); });
}
[[=tag{4}]] @drop_rewrite int k();
static_assert(count(^^k, 4) == 1);

// On a class, with add_members (now).
consteval decorator_result drop5(info p) {
  deannotate(p, reflect_constant(tag{5}));
  return add_members(^^{ int m; }, when::now);
}
@drop5 struct [[=tag{5}, =tag{6}]] S { };
static_assert(count(^^S, 5) == 0 && count(^^S, 6) == 1);

// keep: the declaration is parsed again as written, without it.
consteval decorator_result drop7(info p) {
  deannotate(p, reflect_constant(tag{7}));
  return keep();
}
[[=tag{7}, =tag{8}]] @drop7 int m();
static_assert(count(^^m, 7) == 0 && count(^^m, 8) == 1);
