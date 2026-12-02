// Without -fdecorator-eager-instantiation a decorator that runs per
// instantiation may only change its own class (annotate's rule), also when
// it returns a decorator_result: define_outside from a decorator attached by
// on_instantiation or from an on_finalize of a decorator after the template-head is
// an error.  queue_injection in a decorator that returns a result is
// define_outside (this test used to check that it was an error).
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval decorator_result out(info) { return define_outside(^^{ int o1; }); }

consteval decorator_result attach(info) { return on_instantiation(^^out); }
@attach template <class T> struct S { T v; }; // { dg-error "may only change its own class" }
S<int> s;

consteval decorator_result run_out(info) { return on_finalize(^^out); }
template <class T> @run_out struct R { T v; };
R<int> r; // { dg-error "may only change its own class" }

consteval decorator_result inj(info) {
  queue_injection(^^{ int zz; });
  return keep();
}
@inj int k();

consteval token_sequence inj_ts(info p) {
  queue_injection(^^{ int zz2; });
  return declaration_tokens_of(p);
}
@inj_ts int k2();
int use_zz = zz + zz2;

// { dg-prune-output "use a partial specialization" }
