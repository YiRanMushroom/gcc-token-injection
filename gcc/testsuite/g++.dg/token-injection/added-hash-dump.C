// -fdump-lang-class-final shows the content tag of each added member next
// to "added by" (symbol names of added members): functions, a static data
// member, a nested class; not a written member, an added virtual function
// or data member, or the members of the added nested class.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fdump-lang-class-final" }

#include <meta>

struct D {
  int x = 1;
  int written () const { return x; }
  consteval {
    std::meta::queue_injection (^^{
      int f () const { return x + 1; }
      static inline int counter = 0;
      virtual int v () const { return 2; }
      int y = 3;
      struct N { int g () const { return 4; } };
    });
  }
};

// { dg-final { scan-lang-dump {int f \(\) const \{\n    return x \+ 1;\n  \}  // added by <consteval-block> at [^\n]*added-hash-dump.C:14; tag inj2f47f25a6c8ab8c2\n} class-final } }
// { dg-final { scan-lang-dump {static inline int counter = 0;  // added by <consteval-block> at [^\n]*:14; tag inj81b0559f14bc37b6\n} class-final } }
// { dg-final { scan-lang-dump {virtual int v \(\) const \{\n    return 2;\n  \}  // added by <consteval-block> at [^\n]*:14\n} class-final } }
// { dg-final { scan-lang-dump {int y = 3;  // added by <consteval-block> at [^\n]*:14\n} class-final } }
// { dg-final { scan-lang-dump {struct N \{\n    int g \(\) const \{\n      return 4;\n    \}\n  \};  // added by <consteval-block> at [^\n]*:14; tag injec6d9da47ceb642c\n} class-final } }
// { dg-final { scan-lang-dump {int written \(\) const \{\n    return x;\n  \}\n} class-final } }
