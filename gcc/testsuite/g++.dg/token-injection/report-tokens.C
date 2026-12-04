// P3294R2 §4.6 — __report_tokens(e) prints a token sequence during constant evaluation
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>
using namespace std::literals;

constexpr auto t1 = ^^{ c = };
constexpr auto t2 = ^^{ a + b; };

// TODO(diag): output format and stream are not specified by the paper; the
// patterns assume a note at the call site containing the token spellings.
consteval {
  __report_tokens(^^{ \tokens(t1) \tokens(t2) });   // { dg-message "c = a \\+ b;" }
}

consteval {
  __report_tokens(^^{ int \id("get_"sv, 1) = \(std::meta::reflect_constant(42)); });   // { dg-message "get_1" }
}

consteval {
  __report_tokens(^^{ });   // { dg-message "" }
}
