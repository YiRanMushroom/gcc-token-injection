// A decorated declaration must declare a single entity (owner decision
// 2026-12-02): a second declarator is an error, at namespace scope, at
// block scope and in a class.  An initializer with commas is not a second
// declarator.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using info = std::meta::info;
using namespace std::meta;

consteval decorator_result d(info) { return keep(); }

template <class A, class B> struct Pair { A a; B b; };

@d int a, b;			// { dg-error "a decorated declaration must declare a single entity; split it into separate declarations" }
@d void f(), g();		// { dg-error "a decorated declaration must declare a single entity" }
@d int c = (1, 2);
@d Pair<int, long> p = Pair<int, long>{1, 2};
int x, y;

struct S {
  @d int m, n;			// { dg-error "a decorated declaration must declare a single entity" }
  @d int k = 1;
  int u, v;
};

void h() {
  @d int l1 = 1, l2 = 2;	// { dg-error "a decorated declaration must declare a single entity" }
  @d int l3 = 3;
  int w, z;
}
