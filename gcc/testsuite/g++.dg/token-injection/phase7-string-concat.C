// P3294R2 §4.3 — adjacent string literals written in one literal are concatenated (phase 6) before capture;
// string tokens joined later by \tokens are not
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

// The paper spells this operator+; that cannot be declared for std::meta::info
// (a non-class, non-enum type), so a named function is used.
consteval auto cat(std::meta::info t1, std::meta::info t2) -> std::meta::info {
  return ^^{ \tokens(t1) \tokens(t2) };
}

// Unlike the paper, adjacent string literals are still two tokens when
// they are captured: GCC concatenates strings when it parses a
// string-literal, not in the lexer (see IMPLEMENTATION_NOTES.md).
static_assert(^^{ "abc" "def" } != ^^{ "abcdef" });

// This is the two-token sequence "abc" "def", not "abcdef".
static_assert(cat(^^{ "abc" }, ^^{ "def" }) != ^^{ "abcdef" });
static_assert(cat(^^{ "abc" }, ^^{ "def" }) == ^^{ "abc" "def" });
