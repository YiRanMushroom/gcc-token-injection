// Annotations survive replacement (user decision): the annotations of the
// prototype go to the final entity of the same name and kind, whatever the
// result's tokens say; equal annotations are not added twice; a result
// that does not declare the name loses them, with a warning.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

struct A { int v; };
struct B { int v; };

consteval std::size_t count(info r) { return annotations_of(r).size(); }

// The result drops the attribute from its tokens.
consteval decorator_result strip(info p) {
  return redefine(^^{ int \(id(identifier_of(p)))() { return 1; } });
}
[[=A{1}]] @strip int f();
static_assert(count(^^f) == 1 && extract<A>(annotations_of(^^f)[0]).v == 1);

// The result writes the same annotation again: not duplicated.
consteval token_sequence same(info p) { return declaration_tokens_of(p); }
[[=A{2}]] @same int g();
static_assert(count(^^g) == 1);

// The result adds another annotation: both.
consteval decorator_result add_b(info p) {
  return redefine(^^{ [[=B{3}]] int \(id(identifier_of(p)))(); });
}
@add_b [[=A{4}]] int h();
static_assert(count(^^h) == 2);

// Through a chain of now and deferred edits, on a class.
consteval decorator_result members(info) { return add_members(^^{ int m; }, when::now); }
consteval decorator_result rewrite(info p) {
  return redefine(^^{ struct \(id(identifier_of(p))) { int only; }; }, when::deferred);
}
@rewrite @members struct [[=A{5}]] S { };
static_assert(count(^^S) == 1);

// A renaming result: the annotations are lost.
consteval decorator_result rename(info p) {
  return redefine(^^{ int \(id(identifier_of(p), "_2"))(); });
}
[[=A{6}]] @rename int r(); // { dg-warning "annotations of 'r' are lost: the decorator's result does not declare 'r'" }
