// P4380R1 §2 — ill-formed pack interpolations: `...` with no pack, an unexpanded pack, a separator that is not interpolable
// The paper gives the two valid forms only; the errors follow the ordinary
// rules for pack expansions.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

// `...` inside an interpolation needs a pack in the pattern.
consteval auto no_pack(int x) {
  return ^^{ \(x...) };              // { dg-error "" }
}

// A pack in an interpolation must be expanded there: the `...` after the
// interpolation is only a token.
template <int... Is>
consteval auto unexpanded() {
  return ^^{ \(Is)... };             // { dg-error "" }
}

// The separator form needs the `...`.
template <int... Is>
consteval auto sep_without_pack() {
  return ^^{ \(1; ^^{ + }) };        // { dg-error "" }
}

// The separator is an expression and is parsed where the literal is written.
template <int... Is>
consteval auto bad_sep() {
  return ^^{ \(Is...; undeclared_separator) };   // { dg-error "" }
}

// Nothing may follow the separator.
template <int... Is>
consteval auto two_seps() {
  return ^^{ \(Is...; ^^{ + }; ^^{ - }) };       // { dg-error "" }
}
