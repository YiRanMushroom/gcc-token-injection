// X4: the function must be std::string_view (std::string_view)
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fnative-call" }

#include <meta>
#include <string>
#include <string_view>

using std::meta::native_call;

int f1 (std::string_view);
std::string_view f2 (std::string_view, int);
std::string_view f3 ();
std::string f4 (std::string);
std::wstring_view f5 (std::wstring_view);
std::string_view f6 (const std::string_view &);
struct S { std::string_view m (std::string_view); };
int v;

constexpr auto t1 = native_call (^^f1, ^^{ }); // { dg-error "'int f1\\(std::string_view\\)' does not have the signature 'std::string_view\\(std::string_view\\)'" }
constexpr auto t2 = native_call (^^f2, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t3 = native_call (^^f3, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t4 = native_call (^^f4, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t5 = native_call (^^f5, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t6 = native_call (^^f6, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t7 = native_call (^^S::m, ^^{ }); // { dg-error "does not have the signature" }
constexpr auto t8 = native_call (^^v, ^^{ }); // { dg-error "is not a function" }
constexpr auto t9 = native_call (^^int, ^^{ }); // { dg-error "is not a function" }
