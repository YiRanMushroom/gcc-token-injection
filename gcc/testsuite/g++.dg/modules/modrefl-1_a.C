// Module reflections in a primary module interface unit: current_module,
// the unit queries, reflect_module (macro and string forms), the queries
// on a module reflection; add_module_export of entities attached to this
// module (one function of an overload set, a class, templates, an
// enumeration, an alias, a concept, a namespace, a variable).  The global
// module fragment is not the purview: current_module is null there and
// add_module_export throws.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass -Wno-global-module" }

module;
#include <meta>
static_assert(std::meta::current_module() == std::meta::info{});
static_assert(!std::meta::is_module_interface_unit());
static_assert(!std::meta::is_module_implementation_unit());
static_assert(!std::meta::is_module_partition_unit());
inline int gmf_fn() { return 0; }
consteval {
  try { std::meta::add_module_export(^^gmf_fn); throw 0; }
  catch (std::meta::exception &e) {
    if (std::string_view(e.what()).find("outside the module purview")
	== std::string_view::npos)
      throw 1;
  }
}
export module mr1.core;
// { dg-module-cmi mr1.core }
using namespace std::meta;

constexpr info me = current_module();
static_assert(is_module(me));
static_assert(!is_module_partition(me));
static_assert(module_name_of(me) == "mr1.core");
static_assert(display_string_of(me) == "mr1.core");
static_assert(is_module_interface_unit());
static_assert(!is_module_implementation_unit());
static_assert(!is_module_partition_unit());
static_assert(reflect_module!(mr1.core) == me);
static_assert(reflect_module!(mr1 . core) == me);
static_assert(reflect_module("mr1.core") == me);
static_assert(me != (^^int) && me != info{});
static_assert(!is_function(me) && !is_namespace(me) && !is_type(me));
static_assert(!has_identifier(me));
static_assert(!is_module(^^int) && !is_module(info{}));
static_assert(!is_module_partition(^^int));

consteval bool throws(info (*f)(info)) {
  try { (void) f(me); } catch (std::meta::exception &) { return true; }
  return false;
}
static_assert(throws([](info r) consteval { (void) identifier_of(r); return r; }));
static_assert(throws([](info r) consteval { return type_of(r); }));
static_assert(throws([](info r) consteval { return parent_of(r); }));
static_assert(throws([](info r) consteval { (void) module_name_of(^^int); return r; }));

consteval bool not_imported() {
  try { (void) reflect_module!(no.such.mod); }
  catch (std::meta::exception &e) {
    return std::string_view(e.what()).find("'no.such.mod' is not imported")
	   != std::string_view::npos;
  }
  return false;
}
static_assert(not_imported());

int hidden_fn() { return 1; }
int over(int) { return 2; }
int over(double) { return 3; }
struct S { int v = 4; };
template<class T> struct Box { T v; };
template<class T> T twice(T x) { return x + x; }
template<class T> constexpr T zero = T(5);
enum Color { red, green };
enum class Mode { on, off };
using Int = long;
template<class T> using Ptr = T *;
template<class T> concept Small = sizeof(T) <= 4;
namespace ns1 { int inner() { return 6; } }
int var = 7;
export int already() { return 8; }

consteval {
  add_module_export(^^hidden_fn);
  add_module_export(^^already);		// already exported: nothing
  add_module_export(^^hidden_fn, ^^::);	// its own namespace: allowed
  for (info m : members_of(^^::, access_context::unchecked()))
    if (is_function(m) && has_identifier(m) && identifier_of(m) == "over"
	&& type_of(parameters_of(m)[0]) == ^^int)
      add_module_export(m);
  add_module_export(^^S);
  add_module_export(^^Box);
  add_module_export(^^twice);
  add_module_export(^^zero);
  add_module_export(^^Color);
  add_module_export(^^Mode);
  add_module_export(^^Int);
  add_module_export(^^Ptr);
  add_module_export(^^Small);
  add_module_export(^^ns1);
  add_module_export(^^var);
}
