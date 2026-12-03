// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -fabi-version=21 -fabi-compat-version=21" }
// Before ABI v22 a reference to a template parameter object was written as
// the <source-name> of a global variable: L_Z15_ZTA...E.

#include <meta>

struct C { int i; };
template<const C& r> int k () { return r.i; }
template<C c> int g () { return k<c> (); }
template<std::meta::info R> int m () { return 0; }

int a = g<C{4}> ();
int b = m<std::meta::reflect_constant (C{7})> ();

// { dg-final { scan-assembler "_Z1kIL_Z15_ZTAXtl1CLi4EEEEEiv:" } }
// { dg-final { scan-assembler "_Z1mILDmobL_Z15_ZTAXtl1CLi7EEEEEEiv:" } }
// { dg-final { scan-assembler-not "_Z1kIL_ZTA" } }
// { dg-final { scan-assembler-not "_Z1mILDmobL_ZTA" } }
