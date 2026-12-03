// What modrefl-5_a.C did not export stays invisible.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

import mr5;

namespace n = ns1;				// the namespace name is exported
int a = ns1::inner ();				// { dg-error "'inner' is not a member of 'ns1'" }
int b = lib::not_wrapped ();			// { dg-error "'not_wrapped' is not a member of 'lib'" }
int c = impl_only ();				// { dg-error "'impl_only' was not declared" }
constexpr int (*p) (int) = over;		// the exported over(int)
constexpr double (*q) (double) = over;		// { dg-error "invalid conversion from 'int \\\(\\\*\\\)\\\(int\\\)'" }
constexpr int (*r) (int, int) = lib::add;	// the exported add(int, int)
constexpr double (*s) (double, double) = lib::add;	// { dg-error "invalid conversion from 'int \\\(\\\*\\\)\\\(int, int\\\)'" }
