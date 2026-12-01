// project extension (milestones-r1.md X2) — class(metafn) definitions in scopes other than a namespace: nested and local classes
// Allowed anywhere a class definition may appear.  Since the metafunction
// returns the body and nothing is injected into a namespace, local classes
// need no special rule.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

consteval auto with_next(std::meta::info proto) -> std::meta::token_sequence {
  std::meta::token_sequence body = ^^{ };
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked()))
    body += ^^{ \(type_of(m)) \(std::meta::id(identifier_of(m))) = 41; };
  body += ^^{ int next() const { return v + 1; } };
  return body;
}

struct Outer {
  struct(with_next) Inner {
    int v;
  };
  Inner member;                        // usable by later members
  int get() const { return member.next(); }
  // The nested class's returned body is a complete-class context of Inner,
  // not of Outer: Outer's later members are not visible in default member
  // initializers of Inner beyond the usual rules.
};

int local_use() {
  int captured = 1;
  struct(with_next) Local {
    int v;
  };
  return Local{}.next() + captured - 1;
}

int main() {
  if (Outer{}.get() != 42) __builtin_abort();
  if (local_use() != 42) __builtin_abort();
}
