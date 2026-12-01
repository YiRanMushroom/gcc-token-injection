// P4380R1 §2 — token sequences operate after preprocessing: a macro name captured alone is just an identifier at injection
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

#define PLUS_ONE(x) ((x) + 1)

// Expanded when written: fine.
consteval { queue_injection(^^{ constexpr int a = PLUS_ONE(1); }); }
static_assert(a == 2);

// Not followed by `(`, so the function-like macro is not invoked here; the
// identifier token is captured.
// TODO(diag): the undeclared-name error is expected at this token (§2.11), once
// per injection below.
constexpr auto name_only = ^^{ PLUS_ONE };   // { dg-error "" }
constexpr auto call = ^^{ constexpr int b = \(name_only) (1); };

// `PLUS_ONE` is looked up as an ordinary (undeclared) name here.
consteval { queue_injection(call); }   // { dg-message "injected here" }

// The same through the + operator.
constexpr auto call2 = __builtin_token_concat (__builtin_token_concat (^^{ constexpr int c = }, name_only), ^^{ (1); });
consteval { queue_injection(call2); }  // { dg-message "injected here" }
