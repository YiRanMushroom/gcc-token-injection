// P4380R1 §2.11 — std::constexpr_print_str(stringize(e)) prints a token sequence during constant evaluation
// This is the paper's replacement for the P3294R2-era __report_tokens (which
// M1 keeps as an internal builtin: m1/report-tokens.C).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>

// std::constexpr_print_str (P2758R5) is not in the GCC baseline; this branch
// adds it to <meta>.
// TODO(diag): §2.11 shows clang's form, `note: constexpr message: <text>` at
// the call.  The patterns below only look for the token spellings in order,
// because the spacing of stringize is not specified (m2/stringize.C).

constexpr auto t1 = ^^{ c = };
constexpr auto t2 = ^^{ a + b; };

consteval {
  std::constexpr_print_str(stringize(^^{ \(t1) \(t2) }));   // { dg-message "c\\s*=\\s*a\\s*\\+\\s*b\\s*;" }
}

consteval {
  std::constexpr_print_str(stringize(t1 + t2));             // { dg-message "c\\s*=\\s*a\\s*\\+\\s*b\\s*;" }
}

// Identifiers built with id() and string literals built with str_lit() print
// as their spelling.
consteval {
  auto name = std::meta::id("get_", 1);
  std::constexpr_print_str(stringize(^^{ int \(name) = 0; }));     // { dg-message "get_1" }
}

consteval {
  std::constexpr_print_str(stringize(std::meta::str_lit("x=", 1)));   // { dg-message "\"x=1\"" }
}

// A single token.
consteval {
  std::constexpr_print_str(stringize((^^{ popcount ( })[0]));     // { dg-message "popcount" }
}

// The §2.11 shape: print a piece while building a larger sequence.
consteval std::meta::token_sequence build(std::string_view prefix) {
  auto inits = std::meta::list_builder(^^{ , });
  for (int k = 0; k < 2; ++k) {
    auto pN = std::meta::id(prefix, k);
    auto next_fn = ^^{ static_cast<decltype(\(pN))&&>(\(pN)) };
    std::constexpr_print_str(stringize(next_fn));   // { dg-message "q0.*q0" }
    inits += next_fn;                               // { dg-message "q1.*q1" "second iteration" { target *-*-* } .-1 }
  }
  return inits;
}
consteval { (void) build("q"); }

// The empty sequence prints an empty message.
consteval {
  std::constexpr_print_str(stringize(^^{ }));   // { dg-message "" }
}
