// (needs std::meta::remove: redef replaces the class) Structured decorator results (user decision): std::meta::decorator_result
// with keep / redefine / add_members / define_outside / on_finalize, chained with
// with_next; now operations are seen by the next decorator, deferred ones
// are applied after all decorators, in order.
// { dg-do run }
// { dg-skip-if "needs std::meta::remove (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;
using seq = token_sequence;

consteval std::size_t fields(info c) {
  return nonstatic_data_members_of(c, access_context::unchecked()).size();
}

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

int main() { X x; Y y; if (x.z != 3 || y.z != 3 || y.y != 4) __builtin_abort (); }
