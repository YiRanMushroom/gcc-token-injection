// X2 decorators — a decorator can reject its prototype (P0707 `interface` rule); the failure is reported at the decorator, and the declaration then stays as written
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

consteval auto no_data(std::meta::info proto) -> std::meta::token_sequence {
  if (not nonstatic_data_members_of(proto, std::meta::access_context::unchecked()).empty())
    throw "interfaces may not contain data";
  return ^^{ struct \(std::meta::id(identifier_of(proto))) { virtual int f() const = 0; }; };
}

@no_data struct Good {
  int f() const;
};

@no_data struct Bad {       // { dg-error "uncaught exception" }
  int f() const;
  int data;
};

// After a failed decorator the declaration is parsed as written, so that
// later uses do not cascade.
Bad* later_use = nullptr;  // { dg-bogus "" }
static_assert(sizeof(Bad) == sizeof(int));
