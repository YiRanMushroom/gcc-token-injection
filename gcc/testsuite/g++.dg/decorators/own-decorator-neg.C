// Who may change a declaration: std::meta::set_body, set_initializer and
// the removal of an annotation apply only to the declaration whose
// decorator is running; std::meta::remove of a declaration is an error that
// points to discard and replace.  Every other route is refused: a class
// decorator, its work queue (on_class_completing), on_derived, on_finalize,
// on_definition, a consteval block, a member's decorator acting on a
// sibling, a reflection stored earlier, one obtained with substitute.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval info member_named(info cls, std::string_view n) {
  for (info m : members_of(cls, access_context::unchecked()))
    if (has_identifier(m) && identifier_of(m) == n)
      return m;
  return {};
}

// A class decorator on a member.
consteval decorator_result cls_dec(info cls) {
  set_body(member_named(cls, "f"), ^^{ { return 2; } });	// { dg-error "'set_body' can change only the declaration being decorated; 'int A::f\\(\\)' is not it" }
  return keep();
}
@cls_dec struct A { int f() { return 1; } };	// { dg-message "'int A::f\\(\\)' declared here" }

// Its work queue.
consteval decorator_result completing(info cls) {
  set_initializer(member_named(cls, "x"), ^^{ = 2 });	// { dg-error "'set_initializer' can change only the declaration being decorated; 'B::x' is not it" }
  return keep();
}
consteval decorator_result queue(info) { return on_class_completing(^^completing); }
@queue struct B { int x = 1; };	// { dg-message "'B::x' declared here" }

// on_derived.
consteval decorator_result derived(info cls) {
  set_initializer(member_named(cls, "d"), ^^{ = 2 });	// { dg-error "'set_initializer' can change only the declaration being decorated; 'D::d' is not it" }
  return keep();
}
consteval decorator_result base_dec(info) { return on_derived(^^derived); }
@base_dec struct Base { };
struct D : Base { int d = 1; };	// { dg-message "'D::d' declared here" }

// on_finalize and on_definition of the function itself.
consteval void fin(info f) {
  set_body(f, ^^{ { return 3; } });	// { dg-error "'set_body' can change only the declaration being decorated; 'int g\\(\\)' is not it" }
}
consteval decorator_result later(info) { return on_finalize(^^fin); }
@later int g() { return 1; }		// { dg-message "'int g\\(\\)' declared here" }

consteval void defn(info f) {
  set_body(f, ^^{ { return 3; } });	// { dg-error "'set_body' can change only the declaration being decorated; 'int h\\(\\)' is not it" }
}
consteval decorator_result at_def(info) { return on_definition(^^defn); }
@at_def int h() { return 1; }		// { dg-message "'int h\\(\\)' declared here" }

// A consteval block.
struct C {
  int m = 1;				// { dg-message "'C::m' declared here" }
  consteval { set_initializer(^^m, ^^{ = 2 }); }	// { dg-error "'set_initializer' can change only the declaration being decorated; 'C::m' is not it" }
};

// A member's decorator acting on a sibling.
consteval decorator_result sibling(info m) {
  set_initializer(member_named(parent_of(m), "other"), ^^{ = 2 });	// { dg-error "'set_initializer' can change only the declaration being decorated; 'E::other' is not it" }
  return keep();
}
struct E {
  int other = 1;			// { dg-message "'E::other' declared here" }
  @sibling int self = 1;
};

// A reflection stored earlier, used by another entity's decorator.
int early_fn() { return 1; }		// { dg-message "'int early_fn\\(\\)' declared here" }
constexpr info stored = ^^early_fn;
consteval decorator_result use_stored(info) {
  set_body(stored, ^^{ { return 2; } });	// { dg-error "'set_body' can change only the declaration being decorated; 'int early_fn\\(\\)' is not it" }
  return keep();
}
@use_stored int unrelated();

// A reflection obtained with substitute: a specialization is not the
// template being decorated.
template <class T> T tf(T t) { return t; }	// { dg-message "declared here" }
consteval decorator_result subst(info) {
  set_body(substitute(^^tf, {^^int}), ^^{ { return 0; } });	// { dg-error "'set_body' can change only the declaration being decorated; 'T tf\\(T\\) \\\[with T = int\\\]' is not it" }
  return keep();
}
@subst int unrelated2();

// std::meta::remove of a declaration, even by its own decorator.
consteval decorator_result rm(info v) {
  remove(v);				// { dg-error "'std::meta::remove' removes only annotations; to remove 'rv' use 'return discard\\(\\);' or 'replace'" }
  return keep();
}
@rm int rv = 1;				// { dg-message "'rv' declared here" }

// An annotation of another entity.
struct [[=1]] Annotated { };		// { dg-message "'struct Annotated' declared here" }
consteval decorator_result rm_other(info) {
  remove(annotations_of(^^Annotated)[0]);	// { dg-error "'remove' can change only the declaration being decorated; 'struct Annotated' is not it" }
  return keep();
}
@rm_other int unrelated3;

// { dg-prune-output "in 'constexpr' expansion" }
