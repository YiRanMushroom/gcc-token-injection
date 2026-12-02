// Deferred class completion: what cannot be added to a complete class (it
// would change the layout, the special member functions or the virtual
// functions); each error names the kind and a note says where the class
// was required to be complete.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fmetaclass" }

#include <meta>

using std::meta::queue_injection;

struct B { virtual int g () const { return 0; } };

struct C : B { int a; };
C c;					// { dg-message "required to be complete here" }

consteval { queue_injection (^^C, ^^{ int x; }); }			// { dg-error "cannot add a non-static data member to the complete class 'C'" }
consteval { queue_injection (^^C, ^^{ union { int u; }; }); }		// { dg-error "cannot add a non-static data member" }
consteval { queue_injection (^^C, ^^{ virtual void v (); }); }		// { dg-error "cannot add a virtual function to the complete class 'C'" }
consteval { queue_injection (^^C, ^^{ int g () const { return 1; } }); }	// { dg-error "cannot add a function that overrides a virtual function" }
consteval { queue_injection (^^C, ^^{ C (int); }); }			// { dg-error "cannot add a constructor to the complete class 'C'" }
consteval { queue_injection (^^C, ^^{ template <class T> C (T, T); }); }	// { dg-error "cannot add a constructor" }
consteval { queue_injection (^^C, ^^{ ~C (); }); }			// { dg-error "cannot add a destructor to the complete class 'C'" }
consteval { queue_injection (^^C, ^^{ C &operator= (const C &); }); }	// { dg-error "cannot add a copy assignment operator" }
consteval { queue_injection (^^C, ^^{ C &operator= (C &&); }); }	// { dg-error "cannot add a move assignment operator" }
consteval { queue_injection (^^C, ^^{ using B::g; }); }			// { dg-error "cannot add a using-declaration" }
consteval { queue_injection (^^C, ^^{ operator int () const; }); }	// { dg-error "cannot add the first conversion function" }

// Completed at the end of its definition (a declarator follows).
struct E { int a; } e;			// { dg-message "complete since its definition" }
consteval { queue_injection (^^E, ^^{ int x; }); }			// { dg-error "cannot add a non-static data member to the complete class 'E'" }

// A decorated class is completed at its closing brace.
consteval std::meta::decorator_result keep_it (std::meta::info) { return std::meta::keep (); }
@keep_it struct K { int k; };		// { dg-message "complete since its definition" }
consteval { queue_injection (^^K, ^^{ int x; }); }			// { dg-error "cannot add a non-static data member to the complete class 'K'" }

// A class template specialization: the same rule.
template <class T> struct X { T t; };	// { dg-message "'X<int>' is complete since it was instantiated" }
X<int> xi;
consteval { queue_injection (^^X<int>, ^^{ int y; }); }		// { dg-error "cannot add a non-static data member to the complete class 'X<int>'" }
consteval { queue_injection (^^X<int>, ^^{ int f () const { return t; } }); }
template <> struct X<char> { int c; };	// { dg-message "'X<char>' is complete since its definition" }
consteval { queue_injection (^^X<char>, ^^{ virtual void v (); }); }	// { dg-error "cannot add a virtual function to the complete class 'X<char>'" }
int fi = xi.f ();

// { dg-prune-output "in token sequence injected here" }
