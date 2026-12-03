// Symbol names of added members and class templates of a named module: a
// consteval block of an exported class template injects into each
// specialization, also one an importer instantiates (added-hash-3_b.C);
// the class is attached to the module, so no content tag (and no ICE on
// the TEMPLATE_DECL that owns the specialization).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection" }

module;
#include <meta>
export module addhash3;
// { dg-module-cmi addhash3 }

export template <class T>
struct Box {
  T v;
  consteval {
    std::meta::queue_injection (^^{ T get () const { return v + 1; } });
  }
};

export int use_int () { return Box<int> { 3 }.get (); }

// { dg-final { scan-assembler-not "inj\[0-9a-f\]{16}" } }
