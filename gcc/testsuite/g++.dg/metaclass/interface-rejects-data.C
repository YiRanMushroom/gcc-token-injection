// project extension (milestones-r1.md X2) — a metafunction can reject a prototype (P0707 `interface` rule); the failure is reported at the class
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

consteval auto no_data(std::meta::info proto) -> std::meta::token_sequence {
  if (not nonstatic_data_members_of(proto, std::meta::access_context::unchecked()).empty())
    throw "interfaces may not contain data";
  return ^^{ virtual int f() const = 0; };
}

struct(no_data) Good {
  int f() const;
};

struct(no_data) Bad {       // { dg-error "uncaught exception" }
  int f() const;
  int data;
};

// After a failed transformation Name is an empty class, so that later uses
// do not cascade.
Bad* later_use = nullptr;  // { dg-bogus "" }

static_assert(sizeof(Bad) == 1);
