// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// A template parameter object is an object, not a variable
// ([meta.reflection.queries]), however its reflection is made.

#include <meta>
#include <array>
#include <string_view>

using namespace std::meta;

constexpr info s = reflect_constant_string (std::string_view ("hi"));
constexpr info a = reflect_constant_array (std::array { 1, 2, 3 });

static_assert (is_object (s));
static_assert (!is_variable (s));
static_assert (is_object (a));
static_assert (!is_variable (a));
static_assert (type_of (s) == ^^const char [3]);
static_assert (type_of (a) == ^^const int [3]);
static_assert (has_static_storage_duration (s));
static_assert (!has_parent (s));
static_assert (!has_identifier (s));
static_assert (!has_linkage (a));
static_assert (size_of (a) == 3 * sizeof (int));
static_assert (s == reflect_constant_string (std::string_view ("hi")));
static_assert ([: s :][0] == 'h');
static_assert ([: a :][2] == 3);
static_assert (extract<const char *> (s)[1] == 'i');
static_assert (&extract<const int (&)[3]> (a)[0] == extract<const int *> (a));
static_assert (std::define_static_string ("hi") == extract<const char *> (s));
static_assert (std::define_static_array (std::array { 1, 2, 3 }).data ()
	       == extract<const int *> (a));
static_assert (constant_of (a) == a);

// A class-type template argument is a template parameter object too.
struct C { int x; };
template <C c> struct T { };
constexpr info o = template_arguments_of (^^T <C { 4 }>)[0];
static_assert (is_object (o) && !is_variable (o));
static_assert (o == reflect_constant (C { 4 }));
static_assert (is_object (reflect_constant (C { 4 })));
static_assert (!is_variable (reflect_constant (C { 4 })));
static_assert ([: o :].x == 4);

// The reflection keeps its classification through a template argument.
template <info R> constexpr bool obj = is_object (R) && !is_variable (R);
static_assert (obj <s>);
static_assert (obj <reflect_constant_array (std::array { 1, 2, 3 })>);

// A namespace does not list template parameter objects.
namespace N { constexpr info t = reflect_constant_string (std::string_view ("in N")); }
consteval bool
no_tparm_objects ()
{
  for (info m : members_of (^^N, access_context::unchecked ()))
    if (is_object (m))
      return false;
  return true;
}
static_assert (no_tparm_objects ());
