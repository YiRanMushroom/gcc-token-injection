// P4380R1 §2.3 — std::meta::stringize(token_sequence) and stringize(token) return the text as a char const*
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>
#include <type_traits>

using std::meta::token_sequence;
using namespace std::literals;

// consteval auto stringize(token_sequence) -> char const*;
// consteval auto stringize(token) -> char const*;
static_assert(std::is_same_v<decltype(stringize(^^{ a })), char const*>);
static_assert(std::is_same_v<decltype(stringize((^^{ a })[0])), char const*>);

// A single token is its spelling.
static_assert(stringize((^^{ popcount })[0]) == "popcount"sv);
static_assert(stringize((^^{ << })[0]) == "<<"sv);
static_assert(stringize((^^{ 42ull })[0]) == "42ull"sv);
static_assert(stringize((^^{ "text" })[0]) == "\"text\""sv);
static_assert(stringize(std::meta::id("p", 0)) == "p0"sv);
static_assert(stringize(std::meta::str_lit("a", 1)) == "\"a1\""sv);
static_assert(stringize(^^{ return }) == "return"sv);          // one-token sequence

// The §3.2 use: `char const* op = stringize(^^{ \(operator_of(cond)) });`
static_assert(stringize(^^{ \(std::meta::operators::op_equals_equals) }) == "=="sv);
static_assert(stringize(^^{ \(std::meta::operators::op_less_equals) }) == "<="sv);

// The empty sequence gives the empty string.
static_assert(stringize(^^{ }) == ""sv);

// The result is usable as a null-terminated string after the call returns.
constexpr char const* kept = stringize(^^{ kept });
static_assert(kept[0] == 'k' && kept[4] == '\0');

// DECIDED (see IMPLEMENTATION_NOTES.md): stringize spacing — the format is shown by example only
// and the examples disagree with any simple rule: §2.3 prints
// `popcount(6238072747940578789ull)` (no spaces), §2.11 prints
// `+[]( void const* obj , std::ostream & p0)-> void { return ... }`.
// Implemented only what any format must satisfy: lexing the text again
// gives the same tokens, and the §2.3 call shape has no spaces.
constexpr auto sample = ^^{ auto f(int x) -> int { return x >> 1 > > 2; } };
static_assert(std::meta::tokenize(stringize(sample)) == sample);
static_assert(std::meta::tokenize(stringize(^^{ a + +b - -c })) == ^^{ a + +b - -c });
static_assert(std::meta::tokenize(stringize(^^{ x < ::y })) == ^^{ x < ::y });
static_assert(stringize(^^{ popcount(1ull) }) == "popcount(1ull)"sv);   // TODO(api): from the §2.3 output

// DECIDED (see IMPLEMENTATION_NOTES.md): stringize of artificial tokens — an entity token from
// `\(info)` or a value token from `\(value)` has no spelling.  The AST dump
// in §2.2 is not stringize output.  Implemented: something printable and
// non-empty comes back (display_string_of for an entity, the value's digits
// for an integer); the exact text is not tested, and round-tripping through
// tokenize is not expected to reproduce the token.
static_assert(stringize(^^{ \(^^int) })[0] != '\0');
static_assert(stringize(^^{ \(42) }) == "42"sv);
