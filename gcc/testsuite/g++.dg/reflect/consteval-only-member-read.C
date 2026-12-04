// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// The result object of an immediate invocation of consteval-only class type
// may not be used outside an immediate context ([expr.const.const]), even if
// only a non-consteval-only member is read from it.

#include <meta>

struct S { std::meta::info r; int i; };
struct P { int i; };
consteval S mk () { return {^^int, 1}; }
consteval P mkp () { return {2}; }

void f () { int k = mk ().i; (void) k; }	// { dg-error "consteval-only" }
void take (int);
void f2 () { take (mk ().i); }		// { dg-error "consteval-only" }
void f3 () { (void) mk ().i; }		// { dg-error "consteval-only" }

constexpr int k0 = mk ().i;
int k1 = mk ().i;
consteval int g () { return mk ().i; }
template <class T> constexpr int h () { return mk ().i; }
static_assert (h<int> () == 1);

void
ok ()
{
  int k = mkp ().i;
  constexpr int k2 = mk ().i;
  (void) k;
  (void) k2;
}
