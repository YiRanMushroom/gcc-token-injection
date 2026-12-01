// P4380R1 §2 — \(^^int) is the type int, not the keyword `int`; \(^^std::vector<int>) is one token, not the tokens of its spelling
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <vector>

// A type token combines with cv-qualifiers like any type-name...
consteval { queue_injection(^^{ const \(^^int) ok = 1; }); }
static_assert(ok == 1);

// ...but not with other simple type specifiers, as the keyword would.
constexpr auto bad_unsigned = ^^{ unsigned \(^^int) u = 1; };   // { dg-error "" }
consteval { queue_injection(bad_unsigned); }                    // { dg-message "injected here" }

constexpr auto bad_long = ^^{ long \(^^int) l = 1; };           // { dg-error "" }
consteval { queue_injection(bad_long); }                        // { dg-message "injected here" }

// One token: nothing can be appended to "the template-argument-list".
constexpr auto vec = ^^{ \(^^std::vector<int>) };
// DECISION NEEDED: how artificial tokens compare and count
// The paper defines == and size() but not for entity tokens.  Assumed: one
// token, equal to another entity token for the same entity, never equal to
// written tokens.
static_assert(vec == ^^{ \(^^std::vector<int>) });
static_assert(vec != ^^{ std::vector<int> });
static_assert(^^{ \(^^int) } != ^^{ int });
