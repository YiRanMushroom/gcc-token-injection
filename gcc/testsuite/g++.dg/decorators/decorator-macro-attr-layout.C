// Attributes from decorator macros on a class take effect before its
// layout (the class decorators run at the closing brace, before
// finish_struct): packed, alignas, aligned.  deprecated and maybe_unused on
// functions, variables and classes.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass -Wunused" }

#include <meta>

using namespace std::meta;
using seq = token_sequence;

consteval seq packed(seq, info) { return ^^{ [[gnu::packed]] }; }
consteval seq align(seq args, info) { return ^^{ alignas(\tokens(args)) }; }
consteval seq aligned(seq args, info) { return ^^{ [[gnu::aligned(\tokens(args))]] }; }
consteval seq old(seq, info) { return ^^{ [[deprecated("use the new one")]] }; }
consteval seq unused(seq, info) { return ^^{ [[maybe_unused]] }; }

@packed struct P { char c; int i; };
static_assert(sizeof(P) == 1 + sizeof(int) && alignof(P) == 1);

@align{16} struct A16 { int i; };
static_assert(alignof(A16) == 16 && sizeof(A16) == 16);

@aligned{32} struct G32 { char c; };
static_assert(alignof(G32) == 32);

struct Outer {
  @packed struct In { char c; long l; };
  In in;
};
static_assert(sizeof(Outer::In) == 1 + sizeof(long));

@align{64} int a64;
static_assert(alignof(a64) == 64);

@old int f_old() { return 1; }
@old int v_old = 2;
@old struct C_old { };
int use = f_old()	// { dg-warning "'int f_old\\(\\)' is deprecated: use the new one" }
	  + v_old;	// { dg-warning "'v_old' is deprecated: use the new one" }
C_old c_old;		// { dg-warning "'C_old' is deprecated: use the new one" }

@unused static int f_unused() { return 1; }
@unused static int v_unused = 3;
void g() {
  @unused int local = 1;
}
