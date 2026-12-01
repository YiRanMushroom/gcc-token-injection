// P3294R2 §4.2 — the expression inside an interpolator is parsed (and names in it looked up)
// where the literal is written, unlike the surrounding tokens
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

consteval std::meta::token_sequence ok() {
  return ^^{ undeclared_a + undeclared_b };          // fine: plain tokens
}

consteval std::meta::token_sequence bad1() {
  return ^^{ int x = \(undeclared_name); };          // { dg-error "" }
}

consteval std::meta::token_sequence bad2() {
  return ^^{ \tokens(also_undeclared) };             // { dg-error "" }
}

consteval std::meta::token_sequence bad3() {
  return ^^{ \(1 +) };                               // { dg-error "" }
}
