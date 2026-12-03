// A member decorator that widens `static int y;' to `static long y;'
// (std::meta::replace) breaks a definition outside the class.  Without a
// check the error comes at the definition; with std::meta::has_definition
// the decorator can require the definition to be in the declaration
// (`static inline int y;').
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

using info = std::meta::info;
using namespace std::meta;

consteval decorator_result widen(info m) {
  return replace(^^{ static long \id(identifier_of(m)); });	// { dg-message "previous declaration as 'long int S::y'" }
}

// Without the check: the definition outside the class conflicts.
struct S {
  @widen static int y;
};
int S::y = 2;		// { dg-error "conflicting declaration 'int S::y'" }

// With the check.
consteval decorator_result widen_checked(info m) {
  if (!has_definition(m))
    throw "widen: the declaration and the definition must be together "
	  "(declare the member 'static inline')";
  return replace(^^{ static inline long \id(identifier_of(m)) = 3; });
}

struct T {
  @widen_checked static int y;	// { dg-error "the declaration and the definition must be together" }
};

struct V {
  @widen_checked static inline int y = 3;
};
static_assert(std::is_same_v<decltype(V::y), long>);

// { dg-prune-output "in 'constexpr' expansion" }
