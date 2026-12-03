// Additions to a complete class: what cannot be added (it would change the
// layout, the special member functions or the virtual functions); each
// error names the kind, and a note says the class is complete since its
// definition (or instantiation).  The additions come from the on_finalize
// of the class's own decorator; from anywhere else they are refused.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fmetaclass" }

#include <meta>

using std::meta::queue_injection;
using std::meta::info;

// The class's own decorator adds from its on_finalize (only it may still
// add to the complete class).
template <std::meta::info F>
consteval std::meta::decorator_result fin (std::meta::info)
{ return std::meta::on_finalize (F); }

consteval void c0 (info c) { queue_injection (c, ^^{ int x; }); }			// { dg-error "cannot add a non-static data member to the complete class 'C'" }
consteval void c1 (info c) { queue_injection (c, ^^{ union { int u; }; }); }		// { dg-error "cannot add a non-static data member" }
consteval void c2 (info c) { queue_injection (c, ^^{ virtual void v (); }); }		// { dg-error "cannot add a virtual function to the complete class 'C'" }
consteval void c3 (info c) { queue_injection (c, ^^{ int g () const { return 1; } }); }	// { dg-error "cannot add a function that overrides a virtual function" }
consteval void c4 (info c) { queue_injection (c, ^^{ C (int); }); }			// { dg-error "cannot add a constructor to the complete class 'C'" }
consteval void c5 (info c) { queue_injection (c, ^^{ template <class T> C (T, T); }); }	// { dg-error "cannot add a constructor" }
consteval void c6 (info c) { queue_injection (c, ^^{ ~C (); }); }			// { dg-error "cannot add a destructor to the complete class 'C'" }
consteval void c7 (info c) { queue_injection (c, ^^{ C &operator= (const C &); }); }	// { dg-error "cannot add a copy assignment operator" }
consteval void c8 (info c) { queue_injection (c, ^^{ C &operator= (C &&); }); }	// { dg-error "cannot add a move assignment operator" }
consteval void c9 (info c) { queue_injection (c, ^^{ using B::g; }); }			// { dg-error "cannot add a using-declaration" }
consteval void c10 (info c) { queue_injection (c, ^^{ operator int () const; }); }	// { dg-error "cannot add the first conversion function" }

struct B { virtual int g () const { return 0; } };

@fin<^^c0> @fin<^^c1> @fin<^^c2> @fin<^^c3> @fin<^^c4> @fin<^^c5> @fin<^^c6> @fin<^^c7> @fin<^^c8> @fin<^^c9> @fin<^^c10>
struct C : B { int a; };		// { dg-message "'C' is complete since its definition" }
// After the rejected constructor the implicit default constructor can
// still be defined (it was an ICE in adjust_clone_args, KNOWN_ISSUES 447).
C c;


// A declarator after the class.
consteval void e0 (info c) { queue_injection (c, ^^{ int x; }); }	// { dg-error "cannot add a non-static data member to the complete class 'E'" }
@fin<^^e0> struct E { int a; } e;	// { dg-message "complete since its definition" }

// A decorated class.
consteval std::meta::decorator_result keep_it (std::meta::info) { return std::meta::keep (); }
consteval void k0 (info c) { queue_injection (c, ^^{ int x; }); }	// { dg-error "cannot add a non-static data member to the complete class 'K'" }
@fin<^^k0> @keep_it struct K { int k; };	// { dg-message "complete since its definition" }

// A class template specialization: the same rule.
consteval void x0 (info c) { queue_injection (c, ^^{ int y; }); }	// { dg-error "cannot add a non-static data member to the complete class 'X<int>'" }
consteval void x1 (info c) { queue_injection (c, ^^{ int f () const { return t; } }); }
template <class T> @fin<^^x0> @fin<^^x1> struct X { T t; };	// { dg-message "'X<int>' is complete since it was instantiated" }
X<int> xi;
consteval void x2 (info c) { queue_injection (c, ^^{ virtual void v (); }); }	// { dg-error "cannot add a virtual function to the complete class 'X<char>'" }
template <> @fin<^^x2> struct X<char> { int c; };	// { dg-message "'X<char>' is complete since its definition" }
int fi = xi.f ();

// Anyone but the class's own decorators: an error.
struct Z { int z; };			// { dg-message "'Z' defined here" }
consteval { queue_injection (^^Z, ^^{ int f () const { return z; } }); }	// { dg-error "'Z' is complete; only its own decorators can still add to it" }

// { dg-prune-output "in token sequence injected here" }

// { dg-prune-output "in 'constexpr' expansion" }
