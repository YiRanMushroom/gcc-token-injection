// Symbol names of added members in a header unit: its classes are attached
// to the global module, so the added members carry their content tags, and
// the CMI keeps them (an abi_tag attribute): an importer calls the tagged
// symbols (added-hash-2_b.C).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodule-header -freflection -ftoken-injection" }
// { dg-module-cmi {} }

#include <meta>

struct H {
  int a = 5;
  consteval {
    std::meta::queue_injection (^^{
      int added () const { return a + 1; }
      static inline int sdm = 7;
    });
  }
};
