// Symbol names of added members in the purview of a named module: no
// content tag (the class is defined once, in its module); the added
// members are attached to the module with the class's linkage, so an
// importer can call them (added-hash-1_b.C).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection" }

module;
#include <meta>
export module addhash;
// { dg-module-cmi addhash }

export struct P {
  int a = 3;
  consteval {
    std::meta::queue_injection (^^{
      int at_brace () const { return a + 1; }
      static int stat () { return 40; }
      template <class T> T tmpl (T t) const { return t + a; }
      friend int hidden (const P &p) { return p.a * 2; }
      int out_of_class () const;
      static inline int sdm = 9;
      struct Nested { int n = 11; };
    });
  }
};

int P::out_of_class () const { return a + 100; }

P make_p () { return P {}; }
consteval { std::meta::queue_injection (^^P, ^^{ int later () const { return a + 2; } }); }

export int use_in_module () { return make_p ().later () + make_p ().at_brace (); }

// { dg-final { scan-assembler "_ZNKW7addhash1P12out_of_classEv:" } }
// { dg-final { scan-assembler-not "inj\[0-9a-f\]{16}" } }
