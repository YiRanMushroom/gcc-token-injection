// Not part of the program: compiled by the test "structured_v2" (version 2
// of the table: invoke, unique handles, access contexts).  It compiles iff
// every check holds.
#include <meta>
#include <type_traits>
#include "macros.h"

class C { public: int a; private: double b = 1.0; };
template <class T, int N> struct S { };
enum E { e1, e2, e3 };
struct B { };
struct D : B { };

consteval
{
  std::meta::queue_injection (std::meta::native_call (^^v2_facts,
    ^^{ \(^^C) \(^^S<int, 3>) \(^^E) \(^^D) }));
}

static_assert (n_fields == 2 && first_public && second_private);
static_assert (same_type_handle && same_members);
// The consteval block is at namespace scope: current () has no access to
// C::b, unchecked () has.
static_assert (n_unchecked == 2 && n_unprivileged == 1 && n_current == 1);
static_assert (size == sizeof (C));
static_assert (n_targs == 2 && n_enumerators == 3 && n_bases == 1);
static_assert (has_dmi && resubstituted);
static_assert (std::is_same_v<first_type, int>);
static_assert (template_of_error[0] != 0);
#ifdef SHOW
static_assert (false, std::string_view (template_of_error));
#endif
