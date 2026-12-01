// P4380R1 §2 — <meta> must be included in order to write any token sequence literal
// The type of the literal is the library class std::meta::token_sequence, so
// without the header there is no type for it.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

// No #include <meta> on purpose.

// TODO(diag): wording assumed; something that names <meta>.
constexpr auto t = ^^{ a + b };   // { dg-error "" }

consteval void f() {
  auto u = ^^{ };                 // { dg-error "" }
}
