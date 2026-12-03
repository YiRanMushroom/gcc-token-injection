// Adversarial round 1, rule 13 (reproducer 20): a replaced entity no longer
// exists: only equality and display_string_of apply to a reflection of it.
// { dg-do compile }
// { dg-prune-output "in token sequence injected here" }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <string_view>
using namespace std::meta;

consteval decorator_result rep(info c) {
  return replace(^^{ struct \id(identifier_of(c)) { long a, b; }; });
}
consteval decorator_result stash(info c) {
  return define_outside(^^{ constexpr std::meta::info \id("old_", identifier_of(c)) = \(reflect_constant(c)); });
}
@stash @rep struct R { int a; };	// stash runs on the old R; its define_outside goes to the new one

constexpr bool eq = old_R == old_R && old_R != ^^R;
static_assert(eq);
constexpr std::string_view name = display_string_of(old_R);
constexpr auto n_old = nonstatic_data_members_of(old_R, access_context::unchecked()).size();	// { dg-error "'nonstatic_data_members_of' applied to a reflection of 'struct R', which was replaced" }
constexpr auto id = identifier_of(old_R);	// { dg-error "which was replaced" }
typename [: old_R :] obj;			// { dg-error "was removed" }
