// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro" }

#include <meta>
import mac;
struct S { int v; };
static_assert(sq!(1 + 2) == 9);
constexpr S s{7};
static_assert(s.getv!() == 7);
static_assert(twice!(1 + 2) == 6);
constexpr M m{4};
static_assert(m.fneg!() == -4);
static_assert(fneg_of!(m) == -4);
constexpr W w{5};
static_assert(w++ == 6);
static_assert(w + W{3} == 53);
template <class T> constexpr int tw(T t) { return t + t; }
static_assert(tw(W{2}) == 22);
static_assert(tw(2) == 4);
int main() { return sq!(2) - 4; }
