// X2 — the reserved scopes of prototypes: ns::__details_metafunction_generated::__N and Outer::__details_metafunction_generated_N; identifier_of(proto) stays the written name; members_of and name lookup do not see the reserved scopes
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <string_view>

using seq = std::meta::token_sequence;
constexpr auto ctx = std::meta::access_context::unchecked();

// Decorators return declarations: the class definition with the
// prototype's name around BODY.
consteval std::meta::token_sequence as_class(std::meta::info p, std::meta::token_sequence body) {
  return ^^{ struct \(std::meta::id(identifier_of(p))) { \(body) }; };
}

consteval seq keep_proto(std::meta::info proto) {
  return as_class(proto, ^^{ using proto_type = \(proto); int v; });
}

consteval bool lists_reserved(std::meta::info scope) {
  for (auto m : members_of(scope, ctx))
    if (has_identifier(m)
	and std::string_view(identifier_of(m)).starts_with("__details"))
      return true;
  return false;
}

namespace ns {
  @keep_proto struct Point { int x; };
  @keep_proto @keep_proto struct Twice { };
}

// Namespace scope: ns::__details_metafunction_generated::__N::Point.
constexpr auto proto = dealias(^^ns::Point::proto_type);
static_assert(proto != ^^ns::Point);
static_assert(identifier_of(proto) == "Point");
static_assert(is_namespace(parent_of(proto)));
static_assert(std::string_view(identifier_of(parent_of(proto))).starts_with("__"));
static_assert(identifier_of(parent_of(parent_of(proto)))
	      == "__details_metafunction_generated");
static_assert(parent_of(parent_of(parent_of(proto))) == ^^ns);
static_assert(not lists_reserved(^^ns));
static_assert(members_of(^^ns, ctx).size() == 2);       // Point and Twice

// Each chain stage has a scope of its own.
constexpr auto stage2 = dealias(^^ns::Twice::proto_type);
constexpr auto stage1 = dealias(^^typename [: stage2 :]::proto_type);
static_assert(identifier_of(stage1) == "Twice" and identifier_of(stage2) == "Twice");
static_assert(parent_of(stage1) != parent_of(stage2));
static_assert(parent_of(parent_of(stage1)) == parent_of(parent_of(stage2)));

// Class scope: Outer::__details_metafunction_generated_N::Inner.  The
// written body still sees Outer's names; Outer gets no member.
struct Outer {
  static constexpr int k = 3;
  int data;
  @keep_proto struct Inner { int a[k]; };
};
constexpr auto iproto = dealias(^^Outer::Inner::proto_type);
static_assert(identifier_of(iproto) == "Inner");
static_assert(is_class_type(parent_of(iproto)));
static_assert(std::string_view(identifier_of(parent_of(iproto)))
	      .starts_with("__details_metafunction_generated_"));
static_assert(parent_of(parent_of(iproto)) == ^^Outer);
static_assert(size_of(nonstatic_data_members_of(iproto, ctx)[0]) == 3 * sizeof(int));
static_assert(not lists_reserved(^^Outer));
static_assert(sizeof(Outer) == sizeof(int));

// Block scope: local classes keep the function as their scope (their
// discriminators make the manglings differ).
int local() {
  @keep_proto struct Local { int z; };
  static_assert(parent_of(dealias(^^Local::proto_type)) == parent_of(^^Local));
  static_assert(dealias(^^Local::proto_type) != ^^Local);
  return 0;
}

// Name lookup does not find the reserved scopes from user code.
namespace ns {
  int lookup_check = sizeof(Point);
}
__details_metafunction_generated::__0::Point* p;  // { dg-error "" }
