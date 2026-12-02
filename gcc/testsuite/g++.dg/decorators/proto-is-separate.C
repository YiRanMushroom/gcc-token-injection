// project extension (milestones-r1.md X2) — the prototype is a type of its own: a reflection of it interpolated into the returned body still means the prototype; the final class is reached by writing its name, id(identifier_of(proto))
// PROJECT DESIGN (X2 细则, owner decision): "the prototype class is an
// independent type; a reflection of it inserted into the returned body still
// refers to the prototype, the compiler substitutes nothing.  To get the
// final Name, write it by name; identifier_of(prototype) is Name.
// Declarations carried as tokens (X1, M10) are resolved again by name and so
// naturally refer to the final class."
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>
#include <utility>

using seq = std::meta::token_sequence;

// Decorators return declarations: the class definition with the
// prototype's name around BODY.
consteval std::meta::token_sequence as_class(std::meta::info p, std::meta::token_sequence body) {
  return ^^{ struct \(std::meta::id(identifier_of(p))) { \(body) }; };
}

// Copies data members by type reflection: types that mention the prototype
// keep meaning the prototype.
consteval auto by_reflection(std::meta::info proto) -> seq {
  seq body = ^^{ using proto_type = \(proto); };
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked()))
    body += ^^{ \(type_of(m)) \(std::meta::id(identifier_of(m))) {}; };
  return as_class(proto, body);
}
@by_reflection struct Node {
  Node* next;                           // written inside the prototype: the prototype's Node
  int value;
};
static_assert(not std::is_same_v<Node::proto_type, Node>);
static_assert(std::is_same_v<decltype(Node::next), Node::proto_type*>);
static_assert(not std::is_same_v<decltype(Node::next), Node*>);
static_assert(std::is_same_v<decltype(Node::value), int>);
// The prototype is a complete class with the members as written.
static_assert(std::is_same_v<decltype(Node::proto_type::next), Node::proto_type*>);
static_assert(dealias(^^Node::proto_type) != ^^Node);

// The same for a member function: `Shape* clone()` cloned through
// return_type_of gives the prototype's pointer.
consteval auto fns_by_reflection(std::meta::info proto) -> seq {
  seq body = ^^{ using proto_type = \(proto); };
  for (auto m : members_of(proto, std::meta::access_context::unchecked())) {
    if (not is_function(m) or is_special_member_function(m) or not has_identifier(m)) continue;
    body += ^^{ \(return_type_of(m)) \(std::meta::id(identifier_of(m)))(); };
  }
  return as_class(proto, body);
}
@fns_by_reflection struct Shape {
  Shape* clone();
};
static_assert(std::is_same_v<decltype(std::declval<Shape&>().clone()), Shape::proto_type*>);

// To mean the final class, write its name.
consteval auto by_name(std::meta::info proto) -> seq {
  auto name = std::meta::id(identifier_of(proto));
  return ^^{ struct \(name) {
    \(name)* next = nullptr;
    \(name)* clone();
    static \(name) make();
    \(name)(int) {}                     // a constructor needs the name anyway
    \(name)() = default;
  }; };
}
@by_name struct Shape2 { };
static_assert(std::is_same_v<decltype(Shape2::next), Shape2*>);
static_assert(std::is_same_v<decltype(std::declval<Shape2&>().clone()), Shape2*>);
static_assert(std::is_same_v<decltype(Shape2::make()), Shape2>);
static_assert(std::is_constructible_v<Shape2, int>);

// A metafunction that wants "the same members, about the final class" maps
// the type itself: compare with the prototype and write the name instead.
consteval auto name_or_type(std::meta::info proto, std::meta::info type) -> seq {
  if (type == proto) return ^^{ \(std::meta::id(identifier_of(proto))) };
  if (is_pointer_type(type)) return ^^{ \(name_or_type(proto, remove_pointer(type)))* };
  return ^^{ \(type) };
}
consteval auto remapped(std::meta::info proto) -> seq {
  seq body = ^^{ };
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked()))
    body += ^^{ \(name_or_type(proto, type_of(m))) \(std::meta::id(identifier_of(m))) {}; };
  return as_class(proto, body);
}
@remapped struct List { List* next; List** back; int v; };
static_assert(std::is_same_v<decltype(List::next), List*>);
static_assert(std::is_same_v<decltype(List::back), List**>);

// Declarations carried as tokens are resolved again by name (M10
// declaration cloning; X1 token reflections likewise).
consteval auto cloned(std::meta::info proto) -> seq {
  seq body = ^^{ };
  for (auto m : members_of(proto, std::meta::access_context::unchecked())) {
    if (not is_function(m) or is_special_member_function(m) or not has_identifier(m)) continue;
    auto d = std::meta::declaration_of(m);
    body += ^^{ \(d); };
  }
  return as_class(proto, body);
}
@cloned struct Tree {
  Tree* parent() const;
  void attach(Tree& child);
};
// Plan 3.4: declaration_of gives a semantic clone, not tokens; the types in
// it still mean the prototype.
static_assert(not std::is_same_v<decltype(&Tree::parent), Tree* (Tree::*)() const>);
static_assert(not std::is_same_v<decltype(&Tree::attach), void (Tree::*)(Tree&)>);

// The prototype and the final class are unrelated types: no conversion.
Node::proto_type* p1 = static_cast<Node*>(nullptr);     // { dg-error "" }

// The prototype may escape: nothing prevents it; it is a class with a name no lookup
// finds.  Its member functions declared without a body are simply undefined;
// those with a body are ordinary inline functions of the prototype.
