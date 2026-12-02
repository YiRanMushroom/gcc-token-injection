// (needs std::meta::remove: redef_then replaces the template) Structured decorator results on templates (user decision): before the
// template-head (target: the template) and per specialization (after the
// head, or attached with on_instantiation); define_outside into the
// enclosing or a given namespace.
// { dg-do run }
// { dg-skip-if "needs std::meta::remove (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <functional>

using namespace std::meta;

// Redefining the template, then an on_finalize on the final template.
consteval decorator_result checked(info t) {
  return define_outside(^^{ constexpr int r_members
    = \(reflect_constant((int) nonstatic_data_members_of(substitute(t, {^^int}),
                                                         access_context::unchecked()).size())); });
}
consteval decorator_result redef_then(info t) {
  return redefine(^^{ template <class T> struct \(id(identifier_of(t))) { T a, b; }; })
	   .with_next(on_finalize(^^checked));
}
@redef_then template <class T> struct R { T only; };
static_assert(r_members == 2);

int main() { }
