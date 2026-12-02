// X4: the function must be std::meta::native_result (const char*)
// (user decision 2026-12-02)
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fnative-call" }

#include <meta>
#include <string_view>

using std::meta::native_call;
using std::meta::native_result;

int f1 (const char *);
native_result f2 (const char *, int);
native_result f3 ();
std::string_view f4 (std::string_view);
native_result f5 (std::string_view);
native_result f6 (char *);
struct S { native_result m (const char *); };
int v;
struct native_result_2 { bool ok; const char *text; };
native_result_2 f10 (const char *);
namespace other { struct native_result { bool ok; const char *text; }; }
other::native_result f11 (const char *);

constexpr auto t1 = native_call (^^f1, ^^{ }); // { dg-error "'int f1\\(const char\\*\\)' does not have the signature 'std::meta::native_result\\(const char\\*\\)'" }
constexpr auto t2 = native_call (^^f2, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t3 = native_call (^^f3, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t4 = native_call (^^f4, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t5 = native_call (^^f5, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t6 = native_call (^^f6, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t7 = native_call (^^S::m, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t8 = native_call (^^v, ^^{ }); // { dg-error "is not a function" }
constexpr auto t9 = native_call (^^int, ^^{ }); // { dg-error "is not a function" }
constexpr auto t10 = native_call (^^f10, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t11 = native_call (^^f11, ^^{ }); // { dg-error "does not have the signature" }

// The right signature, with either linkage: accepted (and then not found).
native_result g1 (const char *);
extern "C" native_result g2 (const char *);
constexpr auto u1 = native_call (^^g1, ^^{ }); // { dg-error "no native macro library is loaded" }
constexpr auto u2 = native_call (^^g2, ^^{ }); // { dg-error "no native macro library is loaded" }

static_assert (std::is_standard_layout_v<native_result>);
static_assert (std::is_aggregate_v<native_result>);
static_assert (sizeof (native_result) == 2 * sizeof (void *));
constexpr native_result r { true, "x" };
static_assert (r.ok and r.text[0] == 'x');
