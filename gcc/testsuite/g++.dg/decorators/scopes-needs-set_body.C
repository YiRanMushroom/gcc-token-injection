// X2 decorators — decorated classes in scopes other than a namespace: nested classes (prototype in a hidden nested class) and local classes (prototype a hidden local class); decorated member aliases and member functions
// { dg-do run }
// { dg-skip-if "needs std::meta::set_body (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto with_next(std::meta::info proto) -> seq {
  seq body = ^^{ };
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked()))
    body += ^^{ \(type_of(m)) \(std::meta::id(identifier_of(m))) = 41; };
  body += ^^{ int next() const { return v + 1; } };
  return ^^{ struct \(std::meta::id(identifier_of(proto))) { \(body) }; };
}

struct Outer {
  @with_next struct Inner {
    int v;
  };
  Inner member;                        // usable by later members
  int get() const { return member.next(); }
};

int local_use() {
  int captured = 1;
  @with_next struct Local {
    int v;
  };
  return Local{}.next() + captured - 1;
}

// Two decorators on a local class: every result but the last must be one
// class definition there.
consteval auto plus_one(std::meta::info proto) -> seq {
  return ^^{ struct \(std::meta::id(identifier_of(proto))) { int v; int w = 1; }; };
}
int local_chain() {
  @with_next @plus_one struct L2 { int v; };
  return L2{}.w;                      // with_next copied w with 41
}

// A member function: the prototype is a member of a hidden nested class;
// the decorator emits a member of the class.
consteval auto doubled(std::meta::info f) -> seq {
  auto name = std::meta::id(identifier_of(f));
  return ^^{ int \(name)() const { return 2 * \(std::meta::id(identifier_of(f), "_impl"))(); }
	     int \(std::meta::id(identifier_of(f), "_impl"))() const { return base; } };
}
struct WithMember {
  int base = 21;
  @doubled int value() const;
};

int main() {
  if (Outer{}.get() != 42) __builtin_abort();
  if (local_use() != 42) __builtin_abort();
  if (local_chain() != 41) __builtin_abort();
  if (WithMember{}.value() != 42) __builtin_abort();
}
