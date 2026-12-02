// source_text_of: tokens with a preprocessor directive or an empty
// preprocessor macro between them are consecutive tokens of the
// translation unit after preprocessing, so one piece; the text is that
// of the tokens (combination test, 2026-12-02).  Nothing is said about
// the directive.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }
#include <meta>
#include <string_view>
using seq = std::meta::token_sequence;
using namespace std::literals;
consteval seq text(seq, seq a) { return ^^{ std::string_view(\(std::meta::str_lit(source_text_of(a)))) }; }

constexpr std::string_view t1 = text!(x
#if 0
  + y
#endif
  + z);
static_assert(t1 == "x + z"sv);
constexpr std::string_view t2 = text!(a +
#if 1
  b
#endif
);
static_assert(t2 == "a + b"sv);
#define EMPTY
static_assert(std::meta::source_text_of(^^{ a EMPTY b }) == "a b"sv);
// Without anything from the preprocessor: the text as written.
static_assert(std::meta::source_text_of(^^{ a  /* c */  b }) == "a  /* c */  b"sv);
// Tokens that went through an expansion are still that piece.
consteval seq outer(seq, seq a) { return ^^{ text!(\(a)) }; }
#define MAX 100
static_assert(outer!(MAX + 1) == "100 + 1"sv);
static_assert(outer!(p  +  q) == "p  +  q"sv);
