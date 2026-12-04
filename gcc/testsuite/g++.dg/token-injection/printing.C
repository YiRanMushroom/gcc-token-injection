// How a token sequence is printed.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>
using namespace std::meta;


consteval {
  __report_tokens (^^{ struct S { int x = 0x10; }; });	// { dg-message "token sequence: struct S \\{ int x = 16; \\};" }
  __report_tokens (^^{ "s" u8"t" L"w" 'c' 12_km "x"_s });	// { dg-message "token sequence: \"s\" u8\"t\" L\"w\" 'c' 12_km \"x\"_s" }
  __report_tokens (^^{ <=> ... -> :: [: :] ^^ and });	// { dg-message "token sequence: <=> \\.\\.\\. -> :: \\\[: :\\\] \\^\\^ and" }
  __report_tokens (^^{ \(^^int) \(^^::) \(std::meta::reflect_constant(true)) \(std::meta::reflect_constant(42)) \(std::meta::str_lit("q")) });	// { dg-message "token sequence: \\^\\^int \\^\\^:: std::meta::reflect_constant\\(true\\) std::meta::reflect_constant\\(42\\) \"q\"" }
}

static_assert (^^{ a } == ^^{ b });	// { dg-error "static assertion failed" }
