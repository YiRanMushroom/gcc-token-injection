// Deferred class completion: each point that needs a class complete
// completes it.  After it, adding a data member is an error with a note
// at the point that required the class to be complete.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <type_traits>

using std::meta::queue_injection;

// Object definition.
struct T1 { int a; };
T1 t1;					// { dg-message "required to be complete here" }
consteval { queue_injection (^^T1, ^^{ int added; }); }	// { dg-error "cannot add a non-static data member to the complete class 'T1'" }

// sizeof.
struct T2 { int a; };
int s2 = sizeof (T2);			// { dg-message "required to be complete here" }
consteval { queue_injection (^^T2, ^^{ int added; }); }	// { dg-error "complete class 'T2'" }

// A qualified name.
struct T3 { static constexpr int k = 3; };
int s3 = T3::k;				// { dg-message "required to be complete here" }
consteval { queue_injection (^^T3, ^^{ int added; }); }	// { dg-error "complete class 'T3'" }

// An out-of-class member definition.
struct T4 { int a; int f (); };
int T4::f () { return a; }		// { dg-message "required to be complete here" }
consteval { queue_injection (^^T4, ^^{ int added; }); }	// { dg-error "complete class 'T4'" }

// Derivation.
struct T5 { int a; };
struct D5 : T5 { };			// { dg-message "required to be complete here" }
consteval { queue_injection (^^T5, ^^{ int added; }); }	// { dg-error "complete class 'T5'" }

// Member access.
struct T6 { int a; };
int f6 (T6 *p) { return p->a; }		// { dg-message "required to be complete here" }
consteval { queue_injection (^^T6, ^^{ int added; }); }	// { dg-error "complete class 'T6'" }

// A function definition with a parameter of the class type.
struct T7 { int a; };
void f7 (T7) { }			// { dg-message "required to be complete here" }
consteval { queue_injection (^^T7, ^^{ int added; }); }	// { dg-error "complete class 'T7'" }

// new.
struct T8 { int a; };
T8 *p8 = new T8;			// { dg-message "required to be complete here" }
consteval { queue_injection (^^T8, ^^{ int added; }); }	// { dg-error "complete class 'T8'" }

// A type trait (through std::is_trivially_copyable_v the note points into
// the header, KNOWN_ISSUES).
struct T9 { int a; };
static_assert (__is_trivially_copyable (T9));	// { dg-message "required to be complete here" }
consteval { queue_injection (^^T9, ^^{ int added; }); }	// { dg-error "complete class 'T9'" }

// Reflection queries that need the layout or the members.
struct T10 { int a; };
static_assert (std::meta::size_of (^^T10) == sizeof (int));	// { dg-message "required to be complete here" }
consteval { queue_injection (^^T10, ^^{ int added; }); }	// { dg-error "complete class 'T10'" }

struct T11 { int a; };
static_assert (std::meta::is_complete_type (^^T11));	// { dg-message "required to be complete here" }
consteval { queue_injection (^^T11, ^^{ int added; }); }	// { dg-error "complete class 'T11'" }

struct T12 { int a; };
static_assert (nonstatic_data_members_of (^^T12, std::meta::access_context::unchecked ()).size () == 1);	// { dg-message "required to be complete here" }
consteval { queue_injection (^^T12, ^^{ int added; }); }	// { dg-error "complete class 'T12'" }

// alignof.
struct T13 { int a; };
int s13 = alignof (T13);		// { dg-message "required to be complete here" }
consteval { queue_injection (^^T13, ^^{ int added; }); }	// { dg-error "complete class 'T13'" }

// A data member of another class.
struct T14 { int a; };
struct U14 { T14 m; };			// { dg-message "required to be complete here" }
consteval { queue_injection (^^T14, ^^{ int added; }); }	// { dg-error "complete class 'T14'" }

// Pointers, references and declarations do not need it complete.
struct T15 { int a; };
T15 *p15;
T15 &r15 = *p15;
void f15 (T15);
T15 g15 ();
consteval { queue_injection (^^T15, ^^{ int added; }); }	
static_assert (sizeof (T15) == 2 * sizeof (int));

// A declarator after the closing brace completes the class at once.
struct T16 { int a; } t16;		// { dg-message "complete since its definition" }
consteval { queue_injection (^^T16, ^^{ int added; }); }	// { dg-error "complete class 'T16'" }

// { dg-prune-output "in token sequence injected here" }
