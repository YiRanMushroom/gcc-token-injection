// P4380R1 §3.10, project form (receiver macro) — in expr.name!(...) the name is found by ordinary name lookup from the point of use, never as a member of the receiver's type
// PROJECT DESIGN (milestones-r1.md M7, 不做 "raw-token macros looked up by the
// receiver's type (member macros, ADL)").  The receiver's type plays no part:
// any macro visible by name can be "dotted" onto any expression, and a type
// mismatch shows only in the expanded code.  Selecting by type is what
// `macro_expr` declarations are for (M8, m8/).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto twice(seq receiver, seq) -> seq { return ^^{ ((\(receiver)) * 2) }; }
consteval auto get_v(seq receiver, seq) -> seq { return ^^{ (\(receiver)).v }; }

struct S { int v; };
constexpr S s{21};
constexpr int n = 4;

// Not a member of anything: works on a class object, an int, a literal.
static_assert(s.v.twice!() == 42);
static_assert(n.twice!() == 8);
// DECISION NEEDED: a literal receiver, `3.twice!()`.
// The pp-number `3.` swallows the dot, as in ordinary C++ (`3.f()` is not a
// member call).  Assumed: an error; write `(3).twice!()` or `3 .twice!()`.
constexpr int lit = 3.twice!();
static_assert((3).twice!() == 6);

// Unqualified lookup from the point of use: scopes, hiding, using.
namespace lib {
  consteval auto triple(seq receiver, seq) -> seq { return ^^{ ((\(receiver)) * 3) }; }
  struct T { int v; };
  constexpr int in_lib = n.triple!();
}
static_assert(lib::in_lib == 12);
constexpr int out1 = n.triple!();               // not visible here
namespace user {
  using lib::triple;
  static_assert(n.triple!() == 12);
}
// No ADL through the receiver: `t` is a lib::T, `triple` is still not found.
constexpr lib::T t{1};
constexpr int out2 = t.v.triple!();
constexpr int out3 = t.triple!();

// A member of the receiver's class with the same name comes first (user
// decision 2026-12-01, receiver-member-first.C); only an annotated member
// function is a macro there.
struct HasMember {
  int v;
  constexpr int twice() const { return -1; }    // ordinary member function
  int get_v;                                    // data member named like a macro
};
constexpr HasMember hm{5, 0};
static_assert(hm.twice() == -1);                // ordinary call
static_assert(hm.v.twice!() == 10);             // the macro: int has no members
constexpr int m1 = hm.twice!();                 // the member function, which is not an expression macro
constexpr int m2 = hm.get_v!();                 // the data member

// A static consteval member function with the macro signature is a macro
// under its own name, where ordinary lookup finds it; after a dot it is a
// member like any other and so not usable (KNOWN_ISSUES.md 85).
struct Own {
  int v;
  static consteval auto half(seq receiver, seq) -> seq { return ^^{ ((\(receiver)).v / 2) }; }
  constexpr int use() const { return (*this).half!(); }
  // No implicit `*this`: `half!()` is a plain M4 invocation with an empty
  // receiver, whose expansion `(().v / 2)` does not parse.
  constexpr int bad() const { return half!(); }
};
constexpr int out4 = Own{8}.half!();            // `half` is not visible at namespace scope
constexpr int out5 = Own::half!(ignored);       // qualified M4 invocation: empty receiver again

// A qualified name after the dot is looked up as such (receiver-qualified.C).
constexpr int q1 = n.lib::triple!();
constexpr int q2 = n.::twice!();
constexpr int q3 = n.template twice!();         // M8: the keyword is skipped; this is n.twice!()

// A type mismatch is an error in the expanded code.
constexpr int mm = n.get_v!();                  // int has no member v
// TODO(diag): a note "in expansion of macro get_v" at the invocation.

// Block-scope declarations hide, as for any function.
constexpr int hidden() {
  int twice = 0;
  return n.twice!() + twice;                    // `twice` names a variable here
}

// { dg-error "unable to find numeric literal operator 'operator..twice'" "" { target *-*-* } 27 }
// { dg-error "macro 'triple' has not been declared" "" { target *-*-* } 37 }
// { dg-error "macro 'triple' has not been declared" "" { target *-*-* } 44 }
// { dg-error "no matching function for call to 'triple.const lib::T..'" "" { target *-*-* } 45 }
// { dg-error "'twice!' selects 'constexpr int HasMember::twice.. const', which is no" "" { target *-*-* } 58 }
// { dg-error "member 'HasMember::get_v' is not a macro" "" { target *-*-* } 59 }
// { dg-error "member 'static consteval seq Own::half.seq, seq.' is a raw-token macro" "" { target *-*-* } 67 }
// { dg-message "in expansion of macro 'half'" "" { target *-*-* } 70 }
// { dg-error "expected primary-expression before '.' token" "" { target *-*-* } 66 }
// { dg-error "member 'static consteval seq Own::half.seq, seq.' is a raw-token macro" "" { target *-*-* } 72 }
// { dg-message "in expansion of macro 'half'" "" { target *-*-* } 73 }
// { dg-message "in expansion of macro 'get_v'" "" { target *-*-* } 81 }
// { dg-error "request for member 'v' in 'n', which is of non-class type 'const int'" "" { target *-*-* } 15 }
// { dg-error "'twice' is not a macro" "" { target *-*-* } 87 }
