// std::meta::at_runtime from the decorator application paths of
// decorator-grammar (annotate-extras with decorator-grammar): a decorator
// that returns a decorator_result or a token_sequence, an on_finalize metafunction,
// an on_instantiation metafunction, a decorator macro, a decorator on a
// member; the statements
// are parsed in the namespace enclosing the decorated declaration, not in
// the reserved namespace of its prototype or the decorator's namespace.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <cstdio>

using namespace std::meta;

namespace lib {
  int hits = 0;
  void reg() { hits += 100; }	// Not this one.
  consteval decorator_result reg_dr(info) {
    at_runtime(^^{ reg(); });
    return keep();
  }
  consteval token_sequence reg_ts(info p) {
    at_runtime(^^{ reg(); });
    return declaration_tokens_of(p);
  }
  consteval void reg_void(info) { at_runtime(^^{ reg(); }); }
  consteval decorator_result reg_then(info) { return on_finalize(^^reg_void); }
  consteval decorator_result reg_inst(info) { return on_instantiation(^^reg_void); }
  consteval token_sequence same(info p) { return declaration_tokens_of(p); }
  consteval token_sequence reg_macro(token_sequence, info) {
    at_runtime(^^{ reg(); });
    return ^^{ @lib::same };
  }
  consteval decorator_result reg_redefine(info p) {
    at_runtime(^^{ reg(); });
    return redefine(^^{ int \(id(identifier_of(p)))() { return 4; } });
  }
}

namespace app {
  int hits = 0;
  void reg() { ++hits; }
  @lib::reg_dr int f();
  @lib::reg_ts int g();
  @lib::reg_then int h();
  @lib::reg_redefine int k();
  @lib::reg_inst template <class T> struct Box { T v; };
  Box<int> b1;
  Box<long> b2;
  @lib::reg_macro!() int fm();
  struct Outer {
    @lib::reg_dr void m();
    @lib::reg_macro() int gm();
  };
}

int main() {
  std::printf("%d %d %d\n", app::hits, lib::hits, app::k());
  if (app::hits != 9 || lib::hits != 0 || app::k() != 4)
    __builtin_abort ();
}
// { dg-output "9 0 4" }
