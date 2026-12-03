// add_module_export in a module interface unit: what cannot be exported
// throws std::meta::exception; reflect_module of a module that is not
// imported; queries on a module reflection that do not apply.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

module;
#include <meta>
export module mrneg;
using namespace std::meta;

static int internal_fn() { return 0; }
namespace { int anon_var; }
struct S { int m; static int sm; };
template<class T> struct Box { };
enum E { e1 };
namespace own { int f(); }
namespace other { }
int plain;

consteval { add_module_export(^^internal_fn); }	// { dg-error "'internal_fn\\(\\)' has internal linkage" }
consteval { add_module_export(^^anon_var); }	// { dg-error "has internal linkage" }
consteval { add_module_export(^^S::m); }	// { dg-error "'S::m' is a member of a class" }
consteval { add_module_export(^^S::sm); }	// { dg-error "'S::sm' is a member of a class" }
consteval { struct L { }; add_module_export(^^L); }	// { dg-error "is a local entity" }
consteval { add_module_export(^^own::f, ^^other); }	// { dg-error "attached to this module and is exported where it is declared" }
consteval { add_module_export(^^own, ^^other); }	// { dg-error "namespace 'own' is exported where it is declared" }
consteval { add_module_export(^^plain, ^^int); }	// { dg-error "the second argument does not represent a namespace" }
consteval { add_module_export(info{}); }	// { dg-error "null reflection" }
consteval { add_module_export(reflect_constant(1)); }	// { dg-error "does not represent a namespace-scope entity or a module" }
consteval { add_module_export(^^Box<int>); }	// { dg-error "is a specialization of a template; export the template" }
consteval { add_module_export(^^e1); }	// { dg-error "enumerator of an enumeration attached to this module" }
consteval { add_module_export(^^int); }	// { dg-error "type 'int' is not a class, enumeration or type alias" }
consteval { add_module_export(^^::); }	// { dg-error "the global namespace cannot be exported" }
consteval { add_module_export(current_module()); }	// { dg-error "'mrneg' is the module of this translation unit" }
consteval { add_module_export(current_module(), ^^own); }	// { dg-error "the namespace must be omitted, null or the global namespace" }
consteval { (void) reflect_module!(nope.imported); }	// { dg-error "module 'nope.imported' is not imported by this translation unit" }
consteval { (void) reflect_module!(:nopart); }	// { dg-error "module 'mrneg:nopart' is not imported" }
consteval { (void) reflect_module!(a::b); }	// { dg-error "is not a module name" }
consteval { (void) reflect_module("a."); }	// { dg-error "is not a module name" }
consteval { (void) identifier_of(current_module()); }	// { dg-error "uncaught exception" }
consteval { (void) members_of(current_module(), access_context::unchecked()); }	// { dg-error "uncaught exception" }
consteval { (void) module_name_of(^^int); }	// { dg-error "reflection does not represent a module" }

// Only where a consteval block may make changes.
constexpr bool b = (add_module_export(^^plain), true);	// { dg-error "not evaluated from 'consteval' block" }
