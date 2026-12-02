// export on ordinary declarations in injected tokens (define_outside,
// queue_injection, a raw-token macro) exports them; the names import and
// module used as identifiers in injected tokens are not module declarations.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

module;
#include <meta>
export module ex;
// { dg-module-cmi ex }
using namespace std::meta;

// export in tokens injected at namespace scope of the module purview
consteval decorator_result outside(info e) {
  return define_outside(^^{ export constexpr int \(id(identifier_of(e), "_out")) = 11; });
}
@outside struct B {};
consteval { queue_injection(^^{ export int from_qi() { return 2; } }); }
consteval std::meta::token_sequence mk(std::meta::token_sequence, std::meta::token_sequence) {
  return ^^{ export struct FromMacro { int v = 3; }; };
}
mk!();
consteval { queue_injection(^^{
export namespace exns { int g() { return 4; } }
int not_exported() { return 5; }
}); }
// tokens that are not module declarations: identifiers named import/module
consteval { queue_injection(^^{ export int import = 6; export int module = 7; export int sum() { return import + module; } }); }
