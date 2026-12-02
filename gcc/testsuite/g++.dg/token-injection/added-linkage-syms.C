// Linkage of added member functions: a non-virtual member function that
// metaprogramming adds to a class of the global module has internal
// linkage (a local symbol), at the closing brace and after completion,
// also static member functions, member function templates and their
// specializations, operators, conversion functions and hidden friends.
// Written members, virtual functions, constructors, static data members
// and the member functions of an added nested type keep the class's
// (external) linkage.
// { dg-do compile { target { c++26 && x86_64-*-linux* } } }
// { dg-additional-options "-freflection -ftoken-injection -O0 -fno-inline" }

#include <meta>

struct S {
  int x = 1;
  int written () const { return x; }
  consteval {
    std::meta::queue_injection (^^{
      int added_at_brace () const { return x + 1; }
      static int added_static () { return 5; }
      template <class T> T added_tmpl (T t) const { return t + x; }
      operator long () const { return x; }
      bool operator== (int i) const { return x == i; }
      friend int added_friend (const S &s) { return s.x * 3; }
      virtual int added_virtual () const { return 7; }
      S (int a) : x (a) { }
      S () = default;
      static int added_sdm;
      struct Nested { int nested_fn () const { return 9; } };
    });
  }
};

int S::added_sdm = 4;

S s0;

consteval {
  std::meta::queue_injection (^^S, ^^{
    int added_later () const { return x + 2; }
  });
}

int
use ()
{
  S s;
  S::Nested n;
  return s.written () + s.added_at_brace () + S::added_static ()
	 + s.added_tmpl (1) + long (s) + (s == 1) + added_friend (s)
	 + s.added_virtual () + S (3).x + S::added_sdm + n.nested_fn ()
	 + s.added_later ();
}

// Internal: defined, never global or weak.
// { dg-final { scan-assembler "_ZNK1S14added_at_braceEv:" } }
// { dg-final { scan-assembler-not "\\.(globl|weak)\[ \t\]+_ZNK1S14added_at_braceEv" } }
// { dg-final { scan-assembler-not "\\.(globl|weak)\[ \t\]+_ZN1S12added_staticEv" } }
// { dg-final { scan-assembler-not "\\.(globl|weak)\[ \t\]+_ZNK1S10added_tmplIiEET_S1_" } }
// { dg-final { scan-assembler-not "\\.(globl|weak)\[ \t\]+_ZNK1ScvlEv" } }
// { dg-final { scan-assembler-not "\\.(globl|weak)\[ \t\]+_ZNK1SeqEi" } }
// { dg-final { scan-assembler-not "\\.(globl|weak)\[ \t\]+_Z12added_friendRK1S" } }
// { dg-final { scan-assembler-not "\\.(globl|weak)\[ \t\]+_ZNK1S11added_laterEv" } }
// { dg-final { scan-assembler "_ZNK1S11added_laterEv:" } }
// External (COMDAT): written members, virtual functions, constructors, the
// member functions of the added nested type; the static data member.
// { dg-final { scan-assembler "\\.weak\[ \t\]+_ZNK1S7writtenEv" } }
// { dg-final { scan-assembler "\\.weak\[ \t\]+_ZNK1S13added_virtualEv" } }
// { dg-final { scan-assembler "\\.weak\[ \t\]+_ZN1SC2Ei" } }
// { dg-final { scan-assembler "\\.weak\[ \t\]+_ZNK1S6Nested9nested_fnEv" } }
// { dg-final { scan-assembler "\\.globl\[ \t\]+_ZN1S9added_sdmE" } }
