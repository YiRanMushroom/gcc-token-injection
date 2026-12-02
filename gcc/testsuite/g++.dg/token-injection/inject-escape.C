// Injected tokens that close the class or namespace in which they are
// injected: the same clear message as for a macro expansion
// (combination test, 2026-12-02).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
#include <meta>
struct Y {
  consteval { std::meta::queue_injection(std::meta::tokenize("}; constexpr int smuggled = 6; struct Dummy {")); }	// { dg-error "injected tokens close the class definition in which they are injected" }
};
namespace N {
  consteval { std::meta::queue_injection(std::meta::tokenize("} int q; namespace M {")); }	// { dg-error "injected tokens close the namespace definition in which they are injected" }
}
consteval { std::meta::queue_injection(std::meta::tokenize("int ok; }")); }	// { dg-error "unexpected ... in injected token sequence" }
// { dg-prune-output "in token sequence injected here" }
