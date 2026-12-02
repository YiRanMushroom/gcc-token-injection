// A class decorator that widens `static int y;' to `static long y;'
// (remove + add_members) breaks a definition outside the class.  Without a
// check the error comes at the definition; with std::meta::has_definition
// the decorator can require the definition to be in the declaration
// (`static inline int y;').
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using info = std::meta::info;
using namespace std::meta;

consteval token_sequence widened(info m) {
  remove(m);
  return ^^{ static long \id(identifier_of(m)); };	// { dg-message "previous declaration as 'long int S::y'" }
}

consteval decorator_result widen(info cls) {
  token_sequence ts;
  for (info m : static_data_members_of(cls, access_context::unchecked()))
    if (type_of(m) == ^^int)
      ts += widened(m);
  return add_members(ts);
}

// Without the check: the definition outside the class conflicts.
@widen struct S {
  static int y;
};
int S::y = 2;		// { dg-error "conflicting declaration 'int S::y'" }

// With the check.
consteval decorator_result widen_checked(info cls) {
  token_sequence ts;
  for (info m : static_data_members_of(cls, access_context::unchecked()))
    if (type_of(m) == ^^int)
      {
	if (!has_definition(m))
	  throw "widen: the declaration and the definition must be together "
		"(declare the member 'static inline')";
	ts += widened(m);
      }
  return add_members(ts);
}

@widen_checked struct T {	// { dg-error "the declaration and the definition must be together" }
  static int y;
};

@widen_checked struct V {
  static inline int y = 3;
};
static_assert(std::is_same_v<decltype(V::y), long>);

// { dg-prune-output "in 'constexpr' expansion" }
