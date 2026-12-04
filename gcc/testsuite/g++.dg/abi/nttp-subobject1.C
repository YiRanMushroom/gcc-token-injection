// { dg-do compile { target c++20 } }
// A template argument referring to a subobject is mangled with the Itanium
// <expression> "so <referent type> <expr> [<offset>] <union-selector>* E"
// since ABI v22, also for pointer and reference members of a class NTTP;
// a template parameter object inside another name shares substitutions.

template<const int& r> int f () { return r; }
template<const int* p> int fp () { return *p; }
template<int* p> int fq () { return *p; }
struct C { int i; int j; int a[3]; };
template<C c> int g () { return f<c.j> () + fp<&c.a[1]> (); }
int x = g<C{5, 6, {1, 2, 3}}> ();
struct D { int i; union { int x; int w; }; int a[3]; };
constexpr D s{1, {.w = 4}, {3, 4, 5}};
int y = f<s.w> () + fp<&s.a[1]> () + fp<s.a> () + f<s.i> ();
int gl[3];
int z = fq<&gl[2]> ();
struct P { const int* p; const int& r; };
template<P> int h () { return 0; }
int w = h<P{&s.i, s.a[2]}> ();

struct B0 { int z; };
struct B { int y; };
struct E : B0, B { int i; union { int x; int w; int v; }; int a[3]; };
constexpr E t{{1}, {2}, 3, {.v = 4}, {3, 4, 5}};
struct N { E e[2]; };
constexpr N n{};
struct M { int m[2]; } mm;
template<int& p> int fr () { return p; }
int u = f<t.y> () + f<t.v> () + f<n.e[1].a[2]> () + f<t.z> () + fr<mm.m[1]> () + fq<mm.m> ();
template<D d> int k () { return f<d.a[1]> () + h<P{&d.i, d.w}> (); }
int q = k<D{1, {.w = 3}, {4, 5, 6}}> ();

// { dg-final { scan-assembler "_Z1fIXsoKiL_ZTAXtl1CLi5ELi6EtlA3_iLi1ELi2ELi3EEEEE4EEEiv:" } }
// { dg-final { scan-assembler "_Z2fpIXadsoKiL_ZTAXtl1CLi5ELi6EtlA3_iLi1ELi2ELi3EEEEE12EEEiv:" } }
// { dg-final { scan-assembler "_Z1fIXsoKiL_ZL1sE4_0EEEiv:" } }
// { dg-final { scan-assembler "_Z1fIXsoKiL_ZL1sEEEEiv:" } }
// { dg-final { scan-assembler "_Z2fpIXadsoKiL_ZL1sE12EEEiv:" } }
// { dg-final { scan-assembler "_Z2fpIXadsoKiL_ZL1sE8EEEiv:" } }
// { dg-final { scan-assembler "_Z2fqIXadsoiL_Z2glE8EEEiv:" } }
// { dg-final { scan-assembler "_Z1hIXtl1PadsoKiL_ZL1sEEsoS1_L_ZL1sE16EEEEiv:" } }
// { dg-final { scan-assembler "_Z1fIXsoKiL_ZL1tE4EEEiv:" } }
// { dg-final { scan-assembler "_Z1fIXsoKiL_ZL1tE12_1EEEiv:" } }
// { dg-final { scan-assembler "_Z1fIXsoKiL_ZL1nE52EEEiv:" } }
// { dg-final { scan-assembler "_Z1fIXsoKiL_ZL1tEEEEiv:" } }
// { dg-final { scan-assembler "_Z2frIXsoiL_Z2mmE4EEEiv:" } }
// { dg-final { scan-assembler "_Z2fqIXadsoiL_Z2mmEEEEiv:" } }
