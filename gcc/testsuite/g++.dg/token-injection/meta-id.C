// P4380R1: std::meta::id and std::meta::str_lit make one token from
// strings and integers.  A token is a one-token sequence for now.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string>
#include <string_view>
using namespace std::meta;

static_assert (id ("p", 0) == ^^{ p0 });
static_assert (id ("hello") == ^^{ hello });
static_assert (id (std::string_view ("get_"), std::string ("x"), 12, "_", 3u)
	       == ^^{ get_x12_3 });
static_assert (id ("a", "b") != ^^{ a b });
static_assert (id ("x", 007) == ^^{ x7 });
static_assert (id (u8"u") == ^^{ u });

static_assert (str_lit ("abc") == ^^{ "abc" });
static_assert (str_lit (".", "x", "={}", 3) == ^^{ ".x={}3" });
static_assert (str_lit (1, 2) == ^^{ "12" });
static_assert (str_lit () == ^^{ "" });
static_assert (str_lit ("a\"b") == ^^{ "a\"b" });
static_assert (str_lit ("ab") != id ("ab"));

consteval info params (int n)
{
  info r = ^^{ };
  for (int i = 0; i < n; ++i)
    {
      auto p = id ("_", i);
      r = ^^{ \(r) auto&& \(p) , };
    }
  return r;
}
static_assert (params (0) == ^^{ });
static_assert (params (3) == ^^{ auto&& _0 , auto&& _1 , auto&& _2 , });

consteval {
  __report_tokens (id ("get_", 1));	// { dg-message "token sequence: get_1" }
  __report_tokens (str_lit ("a", 1));	// { dg-message "token sequence: \"a1\"" }
}
