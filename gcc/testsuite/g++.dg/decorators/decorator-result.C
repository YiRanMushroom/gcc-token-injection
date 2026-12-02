// Structured decorator results (user decision): std::meta::decorator_result
// with keep / redefine / add_members / define_outside / on_finalize, chained with
// with_next; now operations are seen by the next decorator, deferred ones
// are applied after all decorators, in order.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;
using seq = token_sequence;

consteval std::size_t fields(info c) {
  return nonstatic_data_members_of(c, access_context::unchecked()).size();
}

// A chain of three results.
consteval decorator_result three(info p) {
  return redefine(^^{ struct \(id(identifier_of(p))) { int a = 1; }; })
	   .with_next(add_members(^^{ int b = 2; }))
	   .with_next(define_outside(^^{ constexpr int three_after = sizeof(Three); }));
}
@three struct Three { };
static_assert(three_after == 2 * sizeof(int));

// Deferred redefine and deferred add_members, in decorator order
// (bottom-up).
consteval decorator_result redef(info p) {
  return redefine(^^{ struct \(id(identifier_of(p))) { int z = 3; }; }, when::deferred);
}
consteval decorator_result addm(info) { return add_members(^^{ int y = 4; }); }
@redef @addm struct X { int x; };	// y added, then all replaced: { z }
@addm @redef struct Y { int x; };	// replaced: { z }, then y added
static_assert(fields(^^X) == 1);
static_assert(fields(^^Y) == 2);

// A now add_members is seen by the next decorator; a deferred one is not.
consteval decorator_result add_now(info) { return add_members(^^{ int n1; }, when::now); }
consteval decorator_result count(info p) {
  return add_members(^^{ static constexpr int count = \(reflect_constant((int) fields(p))); });
}
@count @add_now struct C1 { int a; };
@count @addm struct C2 { int a; };
static_assert(C1::count == 2 && fields(^^C1) == 2);
static_assert(C2::count == 1 && fields(^^C2) == 2);

// keep, and a token_sequence result as a shorthand of redefine (now).
consteval decorator_result keeper(info) { return keep(); }
consteval seq same(info p) { return declaration_tokens_of(p); }
@keeper @same @keeper int k() { return 5; }

// on_finalize runs on the final entity; an on_finalize metafunction may return another on_finalize.
consteval decorator_result t2(info e) {
  return define_outside(^^{ static_assert(t1_ran == 1); constexpr int t2_ran = 2; });
}
consteval decorator_result t1(info e) {
  return define_outside(^^{ constexpr int t1_ran = 1; constexpr bool t1_saw = \(reflect_constant(is_complete_type(e))); })
	   .with_next(on_finalize(^^t2));
}
consteval decorator_result later(info) { return on_finalize(^^t1); }
@later struct L { int v; };
static_assert(t1_saw && t2_ran == 2);

int main() {
  Three t;
  X x;
  Y y;
  if (t.a != 1 || t.b != 2 || x.z != 3 || y.z != 3 || y.y != 4 || k() != 5)
    __builtin_abort ();
}
