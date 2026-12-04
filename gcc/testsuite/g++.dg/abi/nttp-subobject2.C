// { dg-do compile { target c++20 } }
// { dg-additional-options "-fabi-version=21 -fabi-compat-version=21" }
// Before ABI v22 a subobject template argument was written as a member
// access expression.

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

// { dg-final { scan-assembler "_Z1fIXdtL_Z38_ZTAXtl1CLi5ELi6EtlA3_iLi1ELi2ELi3EEEEE1jEEiv:" } }
// { dg-final { scan-assembler "_Z2fpIXadixdtL_Z38_ZTAXtl1CLi5ELi6EtlA3_iLi1ELi2ELi3EEEEE1aLl1EEEiv:" } }
// { dg-final { scan-assembler "_Z1fIXdtL_ZL1sE1iEEiv:" } }
// { dg-final { scan-assembler "_Z2fpIXaddtL_ZL1sE1aEEiv:" } }
// { dg-final { scan-assembler "_Z2fpIXadixdtL_ZL1sE1aLl1EEEiv:" } }
// { dg-final { scan-assembler "_Z2fqIXadixL_Z2glELl2EEEiv:" } }
// { dg-final { scan-assembler "_Z1hIXtl1PaddtL_ZL1sE1iadixdtL_ZL1sE1aLl2EEEEiv:" } }
// { dg-final { scan-assembler-not "_Z\[0-9a-z\]*IXso" } }
// { dg-final { scan-assembler-not "Xtl1Padso" } }
