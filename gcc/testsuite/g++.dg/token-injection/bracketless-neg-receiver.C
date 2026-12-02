// obj.name! where the object is erroneous: no ICE (combination test,
// 2026-12-02).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
#include <meta>
struct N { int v; static constexpr auto getter = ^^{ v }; };
static_assert(undeclared_name.getter! == 4);	// { dg-error "'undeclared_name' was not declared" }
decltype(auto) mk();
static_assert(mk().getter! == 4);	// { dg-error "before deduction of 'auto'" }
