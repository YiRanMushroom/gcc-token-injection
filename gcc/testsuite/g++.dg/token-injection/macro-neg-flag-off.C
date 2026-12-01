// P4380R1 §3, project form (raw-token macro) — the `name!(...)` syntax is only recognised with -fproc-macro
// PROJECT DESIGN (milestones-r1.md, M4): only the invocation sugar needs
// the flag.  The function it would call is ordinary C++ over token sequences
// and compiles with -ftoken-injection alone.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

consteval auto identity(std::meta::token_sequence, std::meta::token_sequence arg) -> std::meta::token_sequence { return arg; }

// Fine without the flag: calling it as a function, and the tokens of an
// invocation inside a literal.
static_assert(identity(^^{ }, ^^{ 1 }) == ^^{ 1 });
constexpr auto ok = ^^{ identity!(1) };
static_assert(ok.size() == 5);

constexpr int a = identity!(1);           // { dg-error "" }
constexpr int b = identity![1];           // { dg-error "" }
constexpr int c = identity!{1};           // { dg-error "" }

void f() {
  identity!(int x = 1;);                  // { dg-error "" }
}
