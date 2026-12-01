// P4380R1 §2.11 — ill-formed tokens are diagnosed at injection, at the offending token inside the literal, with a pointer back to the injection
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

// Writing this is fine; nothing is checked yet.
constexpr auto bad_decl = ^^{ int x = no_such_name; };  // { dg-error "" }
constexpr auto incomplete = ^^{ int y };                // { dg-error "" }
constexpr auto not_a_decl = ^^{ + + };                  // { dg-error "" }

// TODO(diag): assumed shape is an error located on the offending token inside
// the literal (as the paper's Clang output shows) plus a note "in token
// sequence injected here" on the queue_injection call (milestone M3:
// 注入位置诊断链).
struct A {
  consteval { queue_injection(bad_decl); }      // { dg-message "injected here" }
};
struct B {
  consteval { queue_injection(incomplete); }    // { dg-message "injected here" }
};
struct C {
  consteval { queue_injection(not_a_decl); }    // { dg-message "injected here" }
};
