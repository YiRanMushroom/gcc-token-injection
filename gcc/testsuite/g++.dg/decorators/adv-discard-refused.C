// Adversarial round 1, rule 7 (bugs 6, 7, 11; reproducers 12b, 13, 29, 30,
// 30b): what cannot be discarded: non-static data members, virtual
// functions, anonymous unions, namespaces, specializations.
// { dg-do compile }
// { dg-prune-output "in token sequence injected here" }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
using namespace std::meta;

consteval decorator_result dis(info) { return discard(); }

struct M { @dis int m = 7; int k = 8; };	// { dg-error "a non-static data member cannot be discarded" }

struct O {
  @dis union { int m1; long m2; };	// { dg-error "an anonymous union cannot be discarded" }
  int k;
};

struct B { virtual int f() { return 1; } virtual int g() { return 1; } virtual ~B() = default; };
struct D : B {
  @dis int f() override { return 2; }	// { dg-error "a virtual function cannot be discarded" }
  @dis int g() { return 2; }		// { dg-error "a virtual function cannot be discarded" }
  @dis virtual int h() { return 2; }	// { dg-error "a virtual function cannot be discarded" }
  @dis ~D() noexcept { }			// { dg-error "a virtual function cannot be discarded" }
};

@dis namespace N { int x = 1; }		// { dg-error "a namespace cannot be discarded" }

template <class T> struct X { static constexpr int v = 0; };
template <> @dis struct X<char> { static constexpr int v = 1; };	// { dg-error "a specialization cannot be discarded" }

template <class T> int tf(T) { return 0; }
template <> @dis int tf(char) { return 1; }	// { dg-error "a specialization cannot be discarded" }

// Still fine: static data members and non-virtual member functions.
struct S { @dis static int counter; @dis int nv() { return 1; } int k; };
