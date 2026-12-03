// { dg-do compile { target c++20 } }
// A reference to a template parameter object inside another mangled name is
// L <mangled-name> E, L_ZTA...E (ABI v22), not L_Z15_ZTA...E.
// The definitions carry the new names; with the default -fabi-compat-version
// the old names are aliases.

struct C { int i; };
template<const C& r> int k () { return r.i; }
template<const int& r> int q () { return r; }
template<C c> int g () { return k<c> (); }
template<C c> int g2 () { return q<c.i> (); }
template<auto V> struct X { static int f () { return k<V> (); } };
template<C c> const C *h () { return &c; }

int a = g<C{4}> () + g2<C{5}> () + X<C{6}>::f () + (h<C{7}> () != nullptr);

// { dg-final { scan-assembler "_Z1kIL_ZTAXtl1CLi4EEEEEiv:" } }
// { dg-final { scan-assembler "_Z1kIL_ZTAXtl1CLi6EEEEEiv:" } }
// A subobject: the object itself is L_ZTA...E inside the expression.
// { dg-final { scan-assembler "_Z1qIX\[a-z\]*L_ZTAXtl1CLi5EEEE\[0-9a-zA-Z_\]*Eiv:" } }
// Names that refer to the object only through its value are unchanged.
// { dg-final { scan-assembler "_Z1gIXtl1CLi4EEEEiv:" } }
// { dg-final { scan-assembler "_ZN1XIXtl1CLi6EEEE1fEv:" } }
// { dg-final { scan-assembler "_Z1hIXtl1CLi7EEEEPKS0_v:" } }
// { dg-final { scan-assembler "_ZTAXtl1CLi7EEE:" } }
// { dg-final { scan-assembler-not "_Z\[0-9\]+_ZTA\[0-9a-zA-Z_\]*:" } }
