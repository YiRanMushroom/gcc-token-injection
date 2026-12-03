// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// A reflection of a template parameter object mangles as Dm ob L_ZTA...E
// (ABI v22), not Dm ob L_Z15_ZTA...E.

#include <meta>

struct C { int i; };
template<std::meta::info R> int m () { return 0; }

int a = m<std::meta::reflect_constant (C{7})> ();
int b = m<std::meta::reflect_constant_string ("hi")> ();
int c = m<std::meta::reflect_object
	  (std::meta::extract<const C &> (std::meta::reflect_constant (C{8})).i)> ();

// { dg-final { scan-assembler "_Z1mILDmobL_ZTAXtl1CLi7EEEEEEiv:" } }
// { dg-final { scan-assembler "_Z1mILDmobL_ZTAXtlA3_\[0-9a-zA-Z_\]*EEEEEiv:" } }
// { dg-final { scan-assembler "_Z1mILDmob\[a-z\]*L_ZTAXtl1CLi8EEEE\[0-9a-zA-Z_\]*Eiv:" } }
// { dg-final { scan-assembler-not "_Z\[0-9\]+_ZTA\[0-9a-zA-Z_\]*:" } }
