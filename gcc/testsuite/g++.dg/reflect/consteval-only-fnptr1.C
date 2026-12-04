// P4101R1, Consteval-only Values for C++26: a pointer or pointer-to-member
// to an immediate function is a consteval-only value; a constexpr variable
// may hold one, but it must not be used outside an immediate function
// context.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }

consteval int plus1 (int x) { return x + 1; }
consteval int (*getfp ()) (int) { return plus1; }
struct O { consteval int f () const { return 1; } };
struct H { int (*fp) (int); int n; };

constexpr auto b = plus1;
constexpr int (*b2) (int) = &plus1;
constexpr auto b3 = getfp ();
constexpr auto b4 = getfp;
constexpr auto c = b;
constexpr auto pm = &O::f;
constexpr H h{plus1, 1};
struct S { static constexpr auto sm = plus1; };

consteval int f () { return b (1) + c (2) + (O{}.*pm) () + h.fp (0); }
static_assert (b (2) == 3);
static_assert (b2 (2) == 3);
static_assert (b3 (2) == 3);
static_assert (b4 () (2) == 3);
static_assert (S::sm (0) == 1);
static_assert (h.fp (1) == 2);
static_assert (f () == 2 + 3 + 1 + 1);
static_assert (b == plus1);

int n = h.n;		// OK, not consteval-only
int m = b (1);		// OK, constant initialization

// A call through such a variable is an immediate invocation; it is fine
// where it is a constant expression.
int g0 () { return b (1) + (O{}.*pm) () + h.fp (2); }
int g00 () { constexpr auto lb = plus1; return lb (3); }
constexpr int g000 () { return b (1); }

template <typename T>
constexpr int tf (T i) { return b (i); }	// promoted to consteval
static_assert (tf (1) == 2);
int g0000 () { return tf (1); }

void
use_local ()
{
  constexpr auto lb = plus1;
  static_assert (lb (1) == 2);
  if consteval { lb (2); }
  constexpr int k = lb (3);
  (void) k;
}

auto r1 = b;		// { dg-error "initialized with a consteval-only value" }
const auto *r2 = &b;	// { dg-error "initialized with a consteval-only value" }
H r3 = h;		// { dg-error "initialized with a consteval-only value" }
const auto r4 = plus1;	// { dg-error "address of an immediate function" }
void sink (int (*) (int));
void g1 () { sink (b); }	// { dg-error "address of an immediate function|consteval-only value outside" }
void g2 () { auto p = b; }	// { dg-error "initialized with a consteval-only value" }
int g3 (int i) { return b (i); }	// { dg-error "call to consteval function" }
// { dg-error "'i' is not a constant expression" "" { target *-*-* } .-1 }
int g4 (int i) { constexpr auto lb = plus1; return lb (i); } // { dg-error "call to consteval function" }
// { dg-error "'i' is not a constant expression" "" { target *-*-* } .-1 }
int g5 (int i) { return h.fp (i); }	// { dg-error "call to consteval function" }
// { dg-error "'i' is not a constant expression" "" { target *-*-* } .-1 }
int g6 (int i) { return tf (i); }	// { dg-error "call to consteval function" }
// { dg-error "'i' is not a constant expression" "" { target *-*-* } .-1 }
H g7 () { return h; }			// { dg-error "consteval-only value outside" }
void sinkh (H);
void g8 () { sinkh (h); }		// { dg-error "consteval-only value outside" }
const H &g9 () { return h; }		// { dg-error "consteval-only value outside" }
int g10 () { return h.n; }		// OK, not consteval-only
int (*g11 ()) (int) { return h.fp; }	// { dg-error "address of an immediate function" }

// The same for an object with a reflection member.
struct R { decltype (^^int) r; int n; };
constexpr R rr{^^int, 1};
R g12 () { return rr; }			// { dg-error "consteval-only value outside" }
int g13 () { return rr.n; }		// OK
