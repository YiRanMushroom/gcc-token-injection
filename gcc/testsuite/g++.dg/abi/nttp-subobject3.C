// { dg-do compile { target c++20 } }
// { dg-additional-options "-Wabi=21" }

template<const int& r> int f () { return r; }	// { dg-warning "changed between '-fabi-version=21' \\('_Z1fIXdtL_ZL1sE1iEEiv'\\) and '-fabi-version=22' \\('_Z1fIXsoKiL_ZL1sEEEEiv'\\)" }
template<int* p> int fq () { return *p; }	// { dg-warning "changed between '-fabi-version=21' \\('_Z2fqIXadixL_Z2glELl2EEEiv'\\) and '-fabi-version=22' \\('_Z2fqIXadsoiL_Z2glE8EEEiv'\\)" }
struct D { int i; int a[3]; };
constexpr D s{1, {3, 4, 5}};
int y = f<s.i> ();
int gl[3];
int z = fq<&gl[2]> ();
struct P { const int* p; };
template<P> int h () { return 0; }	// { dg-warning "changed between '-fabi-version=21' \\('_Z1hIXtl1PaddtL_ZL1sE1aEEEiv'\\) and '-fabi-version=22' \\('_Z1hIXtl1PadsoKiL_ZL1sE4EEEEiv'\\)" }
int w = h<P{s.a}> ();
