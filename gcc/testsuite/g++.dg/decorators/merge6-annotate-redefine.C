// Annotations survive replacement, also those that std::meta::annotate adds
// to the prototype during the decorators (decorator-grammar with annotate):
// a decorator that returns a token_sequence or a decorator_result is a
// decorator evaluation, where annotate may annotate its prototype.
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

// annotate, then redefine (decorator_result).
consteval decorator_result tag_redefine(info p) {
  annotate(p, reflect_constant(tag{1}));
  return redefine(^^{ int \(id(identifier_of(p)))() { return 1; } });
}
@tag_redefine int f();
static_assert(count(^^f, 1) == 1);

// annotate, then a token_sequence result.
consteval token_sequence tag_ts(info p) {
  annotate(p, reflect_constant(tag{2}));
  return ^^{ int \(id(identifier_of(p)))() { return 2; } };
}
@tag_ts int g();
static_assert(count(^^g, 2) == 1);

// A chain on a class: the first decorator annotates and redefines now, the
// second annotates the new prototype and keeps it; a written annotation.
consteval decorator_result t3(info p) {
  annotate(p, reflect_constant(tag{3}));
  return redefine(^^{ struct \(id(identifier_of(p))) { int a; }; });
}
consteval decorator_result t4(info p) {
  annotate(p, reflect_constant(tag{4}));
  return keep();
}
@t4 @t3 struct [[=tag{5}]] S { };
static_assert(count(^^S, 3) == 1 && count(^^S, 4) == 1 && count(^^S, 5) == 1);
static_assert(nonstatic_data_members_of(^^S, access_context::unchecked()).size() == 1);

// The result writes the annotation that annotate added: not duplicated.
consteval decorator_result t6(info p) {
  annotate(p, reflect_constant(tag{6}));
  return redefine(^^{ [[=tag{6}]] int \(id(identifier_of(p)))(); });
}
@t6 int h();
static_assert(count(^^h, 6) == 1);

// A member function of a plain class.
struct C {
  @tag_redefine int f();
};
static_assert(count(^^C::f, 1) == 1);

// A renaming result loses them, with the warning.
consteval decorator_result tag_rename(info p) {
  annotate(p, reflect_constant(tag{7}));
  return redefine(^^{ int \(id(identifier_of(p), "_2"))(); });
}
@tag_rename int r(); // { dg-warning "annotations of 'r' are lost" }
static_assert(count(^^r_2, 7) == 0);
