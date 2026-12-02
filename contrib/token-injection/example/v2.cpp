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
namespace geo2 { struct P { int x; char c; }; }

consteval
{
  std::meta::queue_injection (std::meta::native_call (^^v2_facts,
    ^^{ \(^^C) \(^^S<int, 3>) \(^^E) \(^^D) \(^^geo2::P) }));
}

// invoke ("lookup", ...), member_offset as bits, source_location as text.
static_assert (lookup_same && lookup_global && lookup_template);
static_assert (std::string_view (lookup_error)
	       == "invoke: lookup: geo2::nope: 'nope' not found");
static_assert (c_offset_bits == __builtin_offsetof (geo2::P, c) * 8);
static_assert (std::string_view (cls_location).find ("v2.cpp:8:")
	       != std::string_view::npos);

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
