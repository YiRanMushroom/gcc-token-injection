// Adversarial round 1, rule 6 (bug 5; reproducers 06b, 19): set_initializer
// does not make a declaration with `extern' and without an initializer
// a definition (its definition is elsewhere: `@si extern int v2; int v2 =
// 2;' gave 42); discard only at the first declaration.  The rest of rule 6
// (decorators of a later declaration, replace of a declaration that is not
// a definition) is not enforced: KNOWN_ISSUES 560.
// { dg-do compile }
// { dg-prune-output "in token sequence injected here" }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
using namespace std::meta;

consteval decorator_result sb(info f) { set_body(f, ^^{ { return 42; } }); return keep(); }
consteval decorator_result si(info v) { set_initializer(v, ^^{ = 42 }); return keep(); }	// { dg-error "this declaration of 'v2' is not its definition" }
consteval decorator_result dis(info) { return discard(); }

@si extern int v2;
int v2 = 2;

int h(int);
int r3 = h(5);
@dis int h(int x) { return x; }	// { dg-error "'discard': only the decorators of the first declaration of 'int h.int.' can change it" }

struct Fwd;
@dis struct Fwd { };		// { dg-error "'discard': only the decorators of the first declaration" }

// The first declaration: fine.
@sb int ok1() { return 1; }
@si int ok2 = 1;
@si extern int ok3 = 1;		// a definition { dg-warning "initialized and declared 'extern'" }
@dis int ok4() { return 3; }
@dis int ok5();			// discard needs only the first declaration

// KNOWN_ISSUES 560: still accepted.
int f1();
@sb int f1() { return 1; }
extern int v1;
@si int v1 = 1;
