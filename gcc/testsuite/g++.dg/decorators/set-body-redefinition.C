// A redefinition of a function whose body came from set_body: after the
// usual "previously defined here", a note at the set_body call.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval decorator_result give (info f)
{
  set_body (f, ^^{ { return 1; } });	// { dg-message "body given by 'set_body' here" }
  return keep ();
}

struct C { @give int f (); };		// { dg-message "previously defined here" }
int C::f () { return 2; }		// { dg-error "redefinition of 'int C::f\\(\\)'" }

@give int g () { return 3; }		// { dg-message "previously defined here" }
int g () { return 4; }			// { dg-error "redefinition of 'int g\\(\\)'" }

// { dg-prune-output "body set here" }
