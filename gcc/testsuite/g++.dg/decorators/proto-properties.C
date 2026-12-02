// project extension (milestones-r1.md X2) — the prototype is a complete class that no name lookup finds; the metafunction runs once, right after `}`
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

using seq = std::meta::token_sequence;

// Decorators return declarations: the class definition with the
// prototype's name around BODY.
consteval std::meta::token_sequence as_class(std::meta::info p, std::meta::token_sequence body) {
  return ^^{ struct \(std::meta::id(identifier_of(p))) { \(body) }; };
}

// Fails the compilation (uncaught exception) unless the prototype looks right.
consteval auto checked(std::meta::info proto) -> seq {
  auto ctx = std::meta::access_context::unchecked();
  if (not is_class_type(proto)) throw "prototype is not a class";
  if (not is_complete_type(proto)) throw "prototype is not complete";
  if (nonstatic_data_members_of(proto, ctx).size() != 2) throw "members missing";
  if (size_of(proto) != 2 * sizeof(int)) throw "layout not done";
  int functions = 0;
  for (auto m : members_of(proto, ctx))
    if (is_function(m) and has_identifier(m)) ++functions;
  if (functions != 2) throw "member functions missing";
  return as_class(proto, ^^{ });
}

int helper_seen_by_body() { return 1; }

@checked struct P {
  int a;
  int b = helper_seen_by_body();
  int f() { return a + later(); }       // bodies are checked as part of the prototype
  int later() { return b; }
};
static_assert(std::is_empty_v<P>);

// identifier_of(proto) is the name the user wrote (X2 细则).  No name lookup
// finds the prototype; a metafunction uses the name to refer to the final
// class (proto-is-separate.C, exit-interface.C).
consteval auto name_check(std::meta::info proto) -> seq {
  if (not has_identifier(proto) or identifier_of(proto) != "Named") throw "unexpected prototype name";
  return as_class(proto, ^^{ });
}
@name_check struct Named {};

// The prototype lives in the scope where the definition was written.
namespace N {
  consteval auto in_n(std::meta::info proto) -> seq {
    if (parent_of(parent_of(parent_of(proto))) != ^^N) throw "unexpected parent";
    return as_class(proto, ^^{ });
  }
  @in_n struct Q {};
}

// The prototype is not a member of its scope as far as anyone can tell.
namespace M {
  consteval auto keep(std::meta::info p) -> seq { return as_class(p, ^^{ int v; }); }
  @keep struct Only {};
  consteval int count_types() {
    int n = 0;
    for (auto m : members_of(^^M, std::meta::access_context::unchecked()))
      if (is_type(m)) ++n;
    return n;
  }
  static_assert(count_types() == 1);
}

// Name is incomplete while the metafunction runs and while the written body
// is parsed there is only the prototype.
// Side effects of parsing the prototype happen once, for the prototype:
// they are not repeated or undone; a friend function defined in the
// written body is a friend of the prototype only, exists, and takes the
// prototype.
consteval auto drop(std::meta::info p) -> seq { return as_class(p, ^^{ }); }
@drop struct Effects {
  static_assert(sizeof(int) >= 2);
  friend constexpr int befriended(Effects*) { return 1; }
  using proto_alias = Effects;
};
int e1 = befriended(static_cast<Effects*>(nullptr));   // { dg-error "" }  the friend takes the prototype, and ADL on the final class does not find it

// The returned body is parsed where the written body was: same lookup
// context, with the class's own members.
constexpr int at_namespace_scope = 5;
consteval auto uses_context(std::meta::info p) -> seq {
  return as_class(p, ^^{ int v = at_namespace_scope; int w = v; });
}
@uses_context struct Ctx {};
static_assert(Ctx{}.w == 5);
