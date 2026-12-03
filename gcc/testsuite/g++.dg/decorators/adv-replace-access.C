// Adversarial round 1, rule 8 (bug 4; reproducer 05): access-specifiers in
// the tokens of a member's replacement apply to the declarations after
// them in the tokens, not to the members written after the replaced one.
// The tokens may begin with an access-specifier.
// { dg-do compile }
// { dg-prune-output "in token sequence injected here" }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
using namespace std::meta;

consteval decorator_result to_public(info m) {
  return replace(^^{ public: int \id(identifier_of(m)); });
}
class C {
  @to_public int a;
  int b = 2;			// { dg-message "declared private here" }
};
int get_a(C c) { return c.a; }
int get_b(C c) { return c.b; }	// { dg-error "private within this context" }

consteval decorator_result to_private(info m) {
  return replace(^^{ int \id(identifier_of(m)); private: int hidden; });
}
struct D {
  @to_private int a;
  int b = 3;
};
int get_db(D d) { return d.b + d.a; }
int get_dh(D d) { return d.hidden; }	// { dg-error "private within this context" }
