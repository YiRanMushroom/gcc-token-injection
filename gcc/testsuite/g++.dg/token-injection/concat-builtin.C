// P4380R1 has + and += on token sequences; until the type model exists
// concatenation is the builtin __builtin_token_concat, or \(a) \(b).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
using std::meta::info;

static_assert (__builtin_token_concat (^^{ a + }, ^^{ b }) == ^^{ a + b });
static_assert (__builtin_token_concat (^^{ }, ^^{ }) == ^^{ });
static_assert (__builtin_token_concat (^^{ ( }, ^^{ ) }) == ^^{ ( ) });
static_assert (__builtin_token_concat (^^{ a }, ^^{ b }) != ^^{ ab });

consteval info repeat (info x, int n)
{
  info r = ^^{ };
  for (int i = 0; i < n; ++i)
    r = __builtin_token_concat (r, x);
  return r;
}
static_assert (repeat (^^{ x , }, 3) == ^^{ x , x , x , });
static_assert (repeat (^^{ x }, 2) == ^^{ \(^^{ x }) \(^^{ x }) });

constexpr auto bad1 = __builtin_token_concat (^^int, ^^{ });	// { dg-error "argument 1 of '__builtin_token_concat' is not a token sequence" }
constexpr auto bad2 = __builtin_token_concat (^^{ }, info{});	// { dg-error "argument 2 of '__builtin_token_concat' is not a token sequence" }
