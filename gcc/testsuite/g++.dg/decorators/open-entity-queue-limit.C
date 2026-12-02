// Decorators on the open entity: the work queue of a class has at most 256
// rounds; a metafunction that attaches itself again forever is an error
// that names the most recent metafunctions.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using info = std::meta::info;
using namespace std::meta;

consteval decorator_result again(info) { return on_class_completing(^^again); }

consteval decorator_result start(info) { return on_class_completing(^^again); }

@start struct Forever { int x; };	// { dg-error "the work queue of 'Forever' is not empty after 256 rounds" }
// { dg-message "again.info.' was attached again in the last round" "" { target *-*-* } .-1 }

// A queue that ends is fine, however many rounds it has.
template <int N>
consteval decorator_result countdown(info) {
  if constexpr (N > 0)
    return on_class_completing(^^countdown<N - 1>);
  else
    return add_members(^^{ static constexpr bool done = true; });
}
consteval decorator_result long_queue(info) { return on_class_completing(^^countdown<250>); }
@long_queue struct Finite { };
static_assert(Finite::done);
