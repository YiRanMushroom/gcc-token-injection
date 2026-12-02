// Attributes from decorator macros that matter to the linker: the macro's
// expansion is applied to the open entity with cplus_decl_attributes when
// the decorators run (a function before its body, a variable after its
// initializer, a class at its closing brace).  visibility, section, used,
// weak, abi_tag, always_inline.
// { dg-do compile { target { { i?86-*-linux* x86_64-*-linux* } && lp64 } } }
// { dg-require-visibility "" }
// { dg-options "-std=c++26 -fmetaclass -O0" }

#include <meta>

using namespace std::meta;
using seq = token_sequence;

consteval seq hidden(seq, info) { return ^^{ [[gnu::visibility("hidden")]] }; }
consteval seq protect(seq, info) { return ^^{ __attribute__((visibility("protected"))) }; }
consteval seq section(seq, info t) {
  return is_function(t) ? ^^{ [[gnu::section(".text.mine")]] }
			: ^^{ [[gnu::section(".data.mine")]] };
}
consteval seq used(seq, info) { return ^^{ [[gnu::used]] }; }
consteval seq weak(seq, info) { return ^^{ [[gnu::weak]] }; }
consteval seq tagged(seq, info) { return ^^{ [[gnu::abi_tag("x")]] }; }
consteval seq inl(seq, info) { return ^^{ [[gnu::always_inline]] }; }

// visibility
@hidden void h_fn() { }
@hidden void h_decl();
void h_decl() { }
@hidden int h_var = 1;
@protect int p_fn() { return 1; }
@hidden struct HC { void m(); static int s; };
void HC::m() { }
int HC::s = 2;
// { dg-final { scan-hidden "_Z4h_fnv" } }
// { dg-final { scan-hidden "_Z6h_declv" } }
// { dg-final { scan-hidden "h_var" } }
// { dg-final { scan-assembler "\\.protected\[ \t\]+_Z4p_fnv" } }
// { dg-final { scan-hidden "_ZN2HC1mEv" } }
// { dg-final { scan-hidden "_ZN2HC1sE" } }

// section
@section void s_fn() { }
@section int s_var = 3;
// { dg-final { scan-assembler "\\.section\[ \t\]+\\.text\\.mine" } }
// { dg-final { scan-assembler "\\.section\[ \t\]+\\.data\\.mine" } }

// used: unreferenced internal entities are still emitted
@used static void u_fn() { }
@used static int u_var = 4;
// { dg-final { scan-assembler "_ZL4u_fnv:" } }
// { dg-final { scan-assembler "_ZL5u_var:" } }

// weak
@weak void w_fn() { }
@weak int w_var = 5;
// { dg-final { scan-assembler "\\.weak\[ \t\]+_Z4w_fnv" } }
// { dg-final { scan-assembler "\\.weak\[ \t\]+w_var" } }

// abi_tag: in the mangled name
@tagged void t_fn() { }
@tagged int t_var = 6;
// { dg-final { scan-assembler "_Z4t_fnB1xv:" } }
// { dg-final { scan-assembler "_Z5t_varB1x:" } }

// always_inline: inlined even at -O0 (noinline and used at -O2:
// decorator-macro-attr-opt.C)
@inl inline int i_fn() { return 7; }
int call_it() { return i_fn(); }
// { dg-final { scan-assembler-not "call\[ \t\]+_Z4i_fnv" } }
