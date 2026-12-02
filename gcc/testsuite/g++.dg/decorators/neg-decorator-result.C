// Structured decorator results: errors.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval decorator_result members(info) { return add_members(^^{ int y; }); }
@members int f(); // { dg-error "'add_members' applies to the definition of a class" }

consteval decorator_result bad_then(info) { return add_members(^^{ int z; }); }
consteval decorator_result run_bad(info) { return on_finalize(^^bad_then); }
@run_bad int g(); // { dg-error "may return only 'keep', 'define_outside'" }

// Templates: add_members on a function template; define_outside from a
// decorator of a specialization.
@members template <class T> T ft(T); // { dg-error "'add_members' applies to the definition of a class" }
consteval decorator_result out(info) { return define_outside(^^{ int o; }); }
template <class T> @out struct Q { T v; }; // { dg-error "needs '-fdecorator-eager-instantiation'" }
Q<int> q;
