// Additions to a complete class: only the on_finalize metafunctions of the
// class's own decorators and of its members' decorators may still add to it
// (the kinds that do not change the layout, cp_complete_class_addition_ok);
// a namespace-scope consteval block or another entity's decorator may not.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

// The class's own decorator.
consteval void add_get(info cls) {
  queue_injection(cls, ^^{ constexpr int get() const { return v; } static constexpr int k = 3; });
}
consteval decorator_result with_get(info) { return on_finalize(^^add_get); }
@with_get struct A { int v = 2; };
static_assert(A{}.get() == 2 && A::k == 3);

// A member's decorator.
consteval void add_twice(info m) {
  queue_injection(parent_of(m), ^^{ constexpr int twice() const { return 2 * n; } });
}
consteval decorator_result with_twice(info) { return on_finalize(^^add_twice); }
struct B { @with_twice int n = 4; };
static_assert(B{}.twice() == 8);

// Anyone else: an error.
struct C { int c; };			// { dg-message "'C' defined here" }
consteval { queue_injection(^^C, ^^{ int extra() const { return 1; } }); }	// { dg-error "'C' is complete; only its own decorators can still add to it" }

consteval void other_fin(info) {
  queue_injection(^^C, ^^{ int more() const { return 1; } });	// { dg-error "'queue_injection' into the class 'C' is allowed only from a decorator of that class" }
}
consteval decorator_result other(info) { return on_finalize(^^other_fin); }
@other struct Other { };

// { dg-prune-output "in 'constexpr' expansion" }
// { dg-prune-output "injects into the class" }
