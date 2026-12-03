// std::meta::discard: after it, the name is not found (a reflection stored
// before still works: adversarial round 1, rule 13); discard is only a
// decorator's own result; a non-static data member cannot be discarded
// (rule 7).
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval decorator_result dis(info) { return discard(); }

@dis struct Gone { int g; };
Gone gone_var;			// { dg-error "'Gone' does not name a type" }

// A reflection kept while the class was processed (by its on_finalize).
consteval void keep_it(info cls) {
  queue_injection(^^{ constexpr std::meta::info stored = ^^\(cls); });
}
consteval decorator_result kept(info) {
  return on_finalize(^^keep_it).with_next(discard());
}
@kept struct Kept { int k; };
typename [: stored :] spliced;	// the class still exists

@dis int gone_fn(int x) { return x; }	// { dg-message "was removed here" }
int call = gone_fn(1);		// { dg-error "'gone_fn' was not declared in this scope" }

struct M {
  @dis int m;			// { dg-error "a non-static data member cannot be discarded" }
  int k;
};
int mk = M{}.m;

// Not from a hook.
consteval decorator_result late(info) { return discard(); }
consteval decorator_result queue_late(info) { return on_finalize(^^late); }
@queue_late struct H { };	// { dg-error "a metafunction run by 'on_finalize' may return only" }

// Not on a specialization (it is not a bound name).
template <class T>
@dis struct Box { T v; };	// { dg-error "'discard' does not apply to 'Box<int>': a specialization of a class template is not a bound name" }
Box<int> bi;

// { dg-prune-output "in 'constexpr' expansion" }
// { dg-prune-output "removed here" }
