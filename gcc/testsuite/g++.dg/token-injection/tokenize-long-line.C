// Lexing a long line with tokenize (and native results, which use the
// same code) after the main file has been read crashed in linemap_add:
// the line table is at depth 0 there and a long line starts a new map.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-ftoken-injection" }

#include <meta>

consteval
{
  std::meta::queue_injection (std::meta::tokenize (
    "constexpr const char *s = \"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\"; constexpr int k = 1;"));
}
static_assert (k == 1);
static_assert (s[399] == 'x' && s[400] == 0);
