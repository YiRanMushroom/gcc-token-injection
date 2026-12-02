// Attributes from decorator macros that must hold when optimizing, with
// -fvisibility=hidden: used keeps unreferenced internal functions and
// variables (the variable's varpool node exists before its decorators
// run), noinline keeps a call to a small function, visibility("default")
// exports a function, a variable and the members of a class.
// { dg-do compile { target { { i?86-*-linux* x86_64-*-linux* } && lp64 } } }
// { dg-require-visibility "" }
// { dg-options "-std=c++26 -fmetaclass -O2 -fvisibility=hidden" }

#include <meta>

using namespace std::meta;
using seq = token_sequence;

consteval seq used(seq, info) { return ^^{ [[gnu::used]] }; }
consteval seq noinl(seq, info) { return ^^{ [[gnu::noinline]] }; }
consteval seq exported(seq, info) { return ^^{ __attribute__((visibility("default"))) }; }

@used static void u_fn() { }
@used static int u_var = 4;
static int not_used = 5;
// { dg-final { scan-assembler "_ZL4u_fnv:" } }
// { dg-final { scan-assembler "_ZL5u_var:" } }
// { dg-final { scan-assembler-not "_ZL8not_used:" } }

@noinl int n_fn(int x) { asm volatile ("" ::: "memory"); return x + 8; }
int call_it(int x) { return n_fn(x); }
// { dg-final { scan-assembler "(call|jmp)\[ \t\]+_Z4n_fni" } }

@exported int e_fn() { return 1; }
@exported int e_var = 2;
@exported struct EC { int m(); };
int EC::m() { return 3; }
int plain() { return 4; }
// { dg-final { scan-not-hidden "_Z4e_fnv" } }
// { dg-final { scan-not-hidden "e_var" } }
// { dg-final { scan-not-hidden "_ZN2EC1mEv" } }
// { dg-final { scan-hidden "_Z5plainv" } }
