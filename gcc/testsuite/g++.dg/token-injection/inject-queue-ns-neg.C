// P4380R1 §4.1 — queue_injection(target_ns, ts): the first argument must reflect a namespace, the second is a token sequence
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

namespace N {}
struct S {};
template <class T> struct T1 {};

// TODO(diag): assumed an uncaught std::meta::exception from the call (as other
// <meta> functions report a bad argument), reported at the consteval block.
consteval { queue_injection(^^S, ^^{ int x; }); }          // { dg-error "" }
consteval { queue_injection(^^int, ^^{ int x; }); }        // { dg-error "" }
consteval { queue_injection(^^T1, ^^{ int x; }); }         // { dg-error "" }
consteval { queue_injection(std::meta::info{}, ^^{ int x; }); }   // { dg-error "" }

// Type errors: no overload takes these.
consteval { queue_injection(^^{ }, ^^{ int x; }); }        // { dg-error "" }
consteval { queue_injection(^^N, ^^int); }                 // { dg-error "" }

// Ill-formed tokens are diagnosed at injection.
constexpr auto bad = ^^{ int y = ; };                       // { dg-error "" }
consteval { queue_injection(^^N, bad); }                    // { dg-message "injected here" }

// Namespace-scope injection takes declarations only.
constexpr auto stmt = ^^{ 1 + 2; };                         // { dg-error "" }
consteval { queue_injection(^^N, stmt); }                   // { dg-message "injected here" }
