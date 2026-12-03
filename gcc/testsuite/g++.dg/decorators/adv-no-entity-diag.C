// Adversarial round 1, bug 8 (reproducers 13, 31): declarations that
// declare no entity get a diagnostic that says so, as decorated
// declarations and as the first declaration of the tokens of a replace.
// { dg-do compile }
// { dg-prune-output "in token sequence injected here" }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
using namespace std::meta;

consteval decorator_result d(info) { return keep(); }

namespace M { int f(int) { return 1; } }
@d using M::f;			// { dg-error "a using-declaration cannot be decorated" }
@d using namespace M;		// { dg-error "a using-directive cannot be decorated" }
template <class T> struct X { T t; };
@d template struct X<int>;	// { dg-error "an explicit instantiation cannot be decorated" }
@d static_assert(true);		// { dg-error "a static_assert-declaration cannot be decorated" }

struct Base { int g() { return 2; } };
consteval decorator_result to_using(info m) { return replace(^^{ using Base::\id(identifier_of(m)); }); }
struct S2 : Base { @to_using int g() { return 3; } };	// { dg-error "must begin with a declaration of 'g'" }
// { dg-message "they begin with a using-declaration, which does not declare 'g'" "" { target *-*-* } .-1 }

consteval decorator_result to_friend(info f) {
  return replace(^^{ friend int \id(identifier_of(f))(struct S1) { return 7; } });
}
struct S1 { @to_friend int f() { return 1; } };	// { dg-error "must begin with a declaration of 'f'" }
// { dg-message "they begin with a friend declaration" "" { target *-*-* } .-1 }
// { dg-bogus "a decorator must be followed by a declaration" "" { target *-*-* } 0 }
// { dg-bogus "decorators on friend declarations" "" { target *-*-* } 0 }
