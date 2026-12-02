// std::meta::remove of a namespace-scope function: only by its own
// decorators, at its first declaration.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval decorator_result drop (info f)
{
  remove (f);	// { dg-error "cannot remove 'int early\\(int\\)': it was declared before this declaration" }
  return keep ();
}

int early (int);	// { dg-message "earlier declaration of 'int early\\(int\\)'" }
@drop int early (int x) { return x; }	// { dg-message "in 'constexpr' expansion" }

int other ();

consteval decorator_result drop_other (info)
{
  remove (^^other);	// { dg-error "cannot remove 'int other\\(\\)' here: a namespace-scope function can only be removed by its own decorators, at its first declaration" }
  return keep ();
}

@drop_other int third ();	// { dg-message "in 'constexpr' expansion" }

consteval {
  remove (^^other);	// { dg-error "cannot remove 'int other\\(\\)' here" }
}

consteval void later (info f)
{
  remove (f);	// { dg-error "cannot remove 'int fin\\(\\)' here" }
}

consteval decorator_result drop_later (info)
{
  return on_finalize (^^later);
}

@drop_later int fin ();	// { dg-message "in 'constexpr' expansion" }

consteval decorator_result drop_twice (info f)
{
  remove (f);
  remove (f);	// { dg-error "'int twice\\(\\)' was already removed" }
  return keep ();
}

@drop_twice int twice ();	// { dg-message "in 'constexpr' expansion" }

// A use of a reflection of the removed function.
consteval decorator_result drop_and_use (info f)
{
  remove (f);
  return define_outside (^^{ int use_it () { return [: \(f) :] (); } });	// { dg-error "'int used\\(\\)' was removed" }
}

@drop_and_use int used () { return 1; }

// A name lookup after the removal finds nothing.
@drop int gone () { return 1; }
int g1 = gone ();	// { dg-error "'gone' was not declared in this scope" }
namespace ns { @drop int nsg () { return 1; } }
int g2 = ns::nsg ();	// { dg-error "'nsg' is not a member of 'ns'" }

// Variables and aliases: the same rule.
consteval decorator_result drop_var (info v)
{
  remove (v);	// { dg-error "cannot remove 'var': it was declared before this declaration" }
  return keep ();
}
extern int var;	// { dg-message "earlier declaration of 'var'" }
@drop_var int var = 1;	// { dg-message "in 'constexpr' expansion" }
int other_var;
using Alias = int;
consteval { remove (^^other_var); }	// { dg-error "cannot remove 'other_var' here: a namespace-scope variable can only be removed by its own decorators" }
consteval { remove (^^Alias); }	// { dg-error "cannot remove 'using Alias = int' here: a namespace-scope alias can only be removed by its own decorators" }
void block ()
{
  @drop_var int local = 1;	// { dg-message "in 'constexpr' expansion" }
}
// { dg-error "'local' is not a member of a class and cannot be removed" "" { target *-*-* } 72 }

// { dg-message "'int gone\\(\\)' was removed here" "" { target *-*-* } 12 }
// { dg-message "'int ns::nsg\\(\\)' was removed here" "" { target *-*-* } 12 }
// { dg-message "removed here" "" { target *-*-* } 47 }
// { dg-message "removed here" "" { target *-*-* } 57 }
// { dg-prune-output "in token sequence injected here" }
