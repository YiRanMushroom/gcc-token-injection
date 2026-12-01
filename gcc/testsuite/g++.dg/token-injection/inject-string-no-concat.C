// P4380R1 §2 — two string-literal tokens joined by interpolation or + are not concatenated at injection (translation phase 6 is over)
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

// Concatenated before capture: one token, injects fine.
consteval { queue_injection(^^{ constexpr const char* ok = "abc" "def"; }); }
static_assert(ok[3] == 'd');

constexpr auto abc = ^^{ "abc" };
constexpr auto def = ^^{ "def" };
constexpr auto two = ^^{ constexpr const char* bad = \(abc) \(def); };  // { dg-error "" "M1: adjacent string tokens are joined when parsed" { xfail *-*-* } }

consteval { queue_injection(two); }   // { dg-message "injected here" "" { xfail *-*-* } }

// str_lit is the way to build one string literal from pieces (§2.2).
consteval {
  queue_injection(^^{ constexpr const char* joined = \(std::meta::str_lit("abc", "def")); });
}
static_assert(joined[3] == 'd');
