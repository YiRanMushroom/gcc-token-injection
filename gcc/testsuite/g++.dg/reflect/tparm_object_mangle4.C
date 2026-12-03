// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -Wabi=21" }
// -Wabi reports the ABI v22 change of references to template parameter
// objects.

#include <meta>

struct C { int i; };
template<const C& r> int k () { return r.i; }	// { dg-warning "the mangled name of .* changed between '-fabi-version=21' \\('_Z1kIL_Z15_ZTAXtl1CLi4EEEEEiv'\\) and '-fabi-version=22' \\('_Z1kIL_ZTAXtl1CLi4EEEEEiv'\\)" }
template<C c> int g () { return k<c> (); }
template<std::meta::info R> int m () { return 0; }	// { dg-warning "the mangled name of .* changed between '-fabi-version=21' \\('_Z1mILDmobL_Z15_ZTAXtl1CLi7EEEEEEiv'\\) and '-fabi-version=22' \\('_Z1mILDmobL_ZTAXtl1CLi7EEEEEEiv'\\)" }

int a = g<C{4}> ();
int b = m<std::meta::reflect_constant (C{7})> ();
