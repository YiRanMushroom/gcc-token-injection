// Native metafunctions with the structured interface.
#include "macros.h"
#include "token_injection_native.hpp"

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// The C table directly: no C++ layer, error checks kept short.
extern "C" tin_result
make_accessors (const tin_api *api, tin_seq args, tin_seq *result)
{
  if (api->version < 1)
    return { false, "make_accessors: needs version 1 of the interface" };
  tin_info cls = 0;
  if (api->seq_size (args) == 1)
    cls = api->token_entity (api->seq_at (args, 0));
  if (!cls || !api->is_class_type (cls))
    return { false, "make_accessors: expected \\(^^C) for a class C" };

  uint32_t n = api->nonstatic_data_members_of (cls, nullptr, 0);
  std::vector<tin_info> members (n);
  api->nonstatic_data_members_of (cls, members.data (), n);

  tin_seq out = api->seq_new ();
  for (tin_info m : members)
    {
      std::string name = api->identifier_of (m);
      tin_info type = api->type_of (m);
      api->seq_append_entity (out, type);
      api->seq_append_text (out, (" const& get_" + name + "() const { return "
                                  + name + "; }\n").c_str ());
      api->seq_append_text (out, ("void set_" + name + "(").c_str ());
      api->seq_append_entity (out, type);
      api->seq_append_text (out, (" const& v) { " + name + " = v; }\n").c_str ());
    }
  *result = out;
  return { true, nullptr };
}

// The typed layer: the argument must be an entity token for a class type;
// try_into<class_type> says why not otherwise.
tin_result
describe_fields (const tin_api *api, tin_seq args, tin_seq *result)
{
  using namespace gtl::native::typed;
  return gtl::native::run (api, args, result, [] (gtl::native::token_sequence in) {
    if (in.size () != 1 || !in[0].entity ())
      throw gtl::native::exception ("describe_fields: expected \\(^^C)");
    class_type cls = handle (in[0].entity ()).into<class_type> ();

    std::vector<data_member> fields = cls.get_data_members ();
    gtl::native::token_sequence out;
    std::string names = "static constexpr const char *field_names[] = { ";
    for (const data_member &f : fields)
      names += "\"" + std::string (f.get_identifier ()) + "\", ";
    names += "};\n";
    out += names;
    out += "static constexpr int field_count = "
           + std::to_string (fields.size ()) + ";\n";
    out += "template<class F> void for_each_field(F f) {";
    for (const data_member &f : fields)
      {
        out += "f(\"" + std::string (f.get_identifier ()) + "\", this->";
        out += f;  // an entity token for the member
        out += ");";
      }
    out += "}\n";
    return out;
  });
}

extern "C" tin_result
needs_v99 (const tin_api *api, tin_seq args, tin_seq *result)
{
  return gtl::native::run<99> (api, args, result, [] (gtl::native::token_sequence in) {
    return in;
  });
}

extern "C" tin_result
bad_handle (const tin_api *api, tin_seq args, tin_seq *result)
{
  (void) args;
  api->seq_at (12345, 0);
  *result = api->seq_new ();
  return { true, nullptr };
}

// Version 2 of the table.

// \(^^C) \(^^S) \(^^E) \(^^D) -> facts about the entities, computed with
// gtl::native::invoke, as constexpr variables that v2.cpp checks.
tin_result
v2_facts (const tin_api *api, tin_seq args, tin_seq *result)
{
  return gtl::native::run<2> (api, args, result, [] (gtl::native::token_sequence in) {
    gtl::native::info cls = in[0].entity ();   // a class with a private member
    gtl::native::info spec = in[1].entity ();  // a template specialization
    gtl::native::info en = in[2].entity ();    // an enumeration
    gtl::native::info der = in[3].entity ();   // a class with one base
    gtl::native::token_sequence out;
    auto num = [&] (const char *name, long long v) {
      out += std::string ("constexpr long long ") + name + " = "
             + std::to_string (v) + ";";
    };
    std::vector<gtl::native::info> dm = gtl::native::nonstatic_data_members_of (cls);
    num ("n_fields", dm.size ());
    num ("first_public", gtl::native::is_public (dm[0]));
    num ("second_private", gtl::native::is_private (dm[1]));
    // Unique handles: the same reflection, the same handle.
    num ("same_type_handle", gtl::native::type_of (dm[0]) == gtl::native::type_of (dm[0]));
    num ("same_members", gtl::native::members_of (cls) == gtl::native::members_of (cls));
    // Access contexts: native_call is called in a function that has no
    // access to the private member.
    num ("n_unchecked", gtl::native::invoke<std::vector<gtl::native::info>> (
           "nonstatic_data_members_of", cls).size ());
    num ("n_unprivileged", gtl::native::invoke<std::vector<gtl::native::info>> (
           "nonstatic_data_members_of", cls,
           gtl::native::access::unprivileged).size ());
    num ("n_current", gtl::native::invoke<std::vector<gtl::native::info>> (
           "nonstatic_data_members_of", cls, gtl::native::access::current).size ());
    num ("size", gtl::native::size_of (cls));
    num ("n_targs", gtl::native::template_arguments_of (spec).size ());
    num ("n_enumerators", gtl::native::enumerators_of (en).size ());
    num ("n_bases", gtl::native::bases_of (der).size ());
    num ("has_dmi", gtl::native::has_default_member_initializer (dm[1]));
    // A template from its specialization, substituted again: the same.
    num ("resubstituted",
         gtl::native::substitute (gtl::native::template_of (spec),
                          gtl::native::template_arguments_of (spec)) == spec);
    // A std::meta::exception comes back as a message.
    std::string msg;
    try { gtl::native::template_of (cls); }
    catch (const gtl::native::exception &e) { msg = e.what (); }
    out += "constexpr const char *template_of_error = \"" + msg + "\";";
    // lookup by qualified name: the same handles as the entity tokens.
    gtl::native::info p = in[4].entity ();     // geo2::P
    num ("lookup_same", gtl::native::lookup ("geo2::P") == p
                        && gtl::native::lookup ("::geo2::P") == p);
    num ("lookup_global",
         gtl::native::lookup ("::") == gtl::native::parent_of (gtl::native::parent_of (p)));
    num ("lookup_template", gtl::native::lookup ("S") == gtl::native::template_of (spec));
    std::string lmsg;
    try { gtl::native::lookup ("geo2::nope"); }
    catch (const gtl::native::exception &e) { lmsg = e.what (); }
    out += "constexpr const char *lookup_error = \"" + lmsg + "\";";
    // member_offset as bits, source_location as "file:line:column".
    num ("c_offset_bits",
         gtl::native::offset_of (gtl::native::nonstatic_data_members_of (p)[1]));
    out += "constexpr const char *cls_location = \""
           + std::string (gtl::native::source_location_of (cls)) + "\";";
    // The type of the first member, as an entity token.
    out += "using first_type = ";
    out += gtl::native::type_of (dm[0]);
    out += ";";
    return out;
  });
}

// a b c -> an error at b (the second token of the argument), a warning at
// a and a note at c, where they are written.
extern "C" tin_result
report_second (const tin_api *api, tin_seq args, tin_seq *result)
{
  api->warning_at (api->seq_at (args, 0), "first argument is suspicious");
  api->error_at (api->seq_at (args, 1), "second argument rejected");
  api->note_at (api->seq_at (args, 2), "third argument noted");
  *result = api->seq_new ();
  return { true, nullptr };
}

// "path" -> the content of the file as one string literal; the file
// becomes a dependency of the translation unit (-MD).
tin_result
read_text (const tin_api *api, tin_seq args, tin_seq *result)
{
  return gtl::native::run<2> (api, args, result, [] (gtl::native::token_sequence in) {
    std::string lit (in[0].spelling ().value_or (""));
    if (lit.size () < 2 || lit.front () != '"')
      throw gtl::native::token_error (in[0], "read_text: expected a string literal");
    std::string path = lit.substr (1, lit.size () - 2);
    std::ifstream f (path, std::ios::binary);
    if (!f)
      throw gtl::native::token_error (in[0], "read_text: cannot open " + path);
    gtl::native::depend_on_file (path);
    std::stringstream content;
    content << f.rdbuf ();
    std::string out = "\"";
    for (char c : content.str ())
      if (c == '\n')
        out += "\\n";
      else if (c == '"' || c == '\\')
        out += std::string ("\\") + c;
      else
        out += c;
    out += "\"";
    gtl::native::token_sequence seq;
    seq += out;
    return seq;
  });
}

// Version 3 of the table: invoke by reflection.

// \(^^lib::square) \(^^lib::twice) -> facts computed by calling functions
// of v3.cpp given as reflections, as constexpr variables that v3.cpp
// checks; the failures as their messages.
tin_result
v3_facts (const tin_api *api, tin_seq args, tin_seq *result)
{
  return gtl::native::run<3> (api, args, result, [api] (gtl::native::token_sequence in) {
    gtl::native::info square = in[0].entity ();  // passed as an argument
    gtl::native::info twice = in[1].entity ();   // a function template
    gtl::native::token_sequence out;
    auto num = [&] (const char *name, long long v) {
      out += std::string ("constexpr long long ") + name + " = "
             + std::to_string (v) + ";";
    };
    auto text = [&] (const char *name, std::string_view v) {
      out += std::string ("constexpr const char *") + name + " = \""
             + std::string (v) + "\";";
    };
    auto error = [&] (const char *name, auto f) {
      std::string msg = "no error";
      try { f (); }
      catch (const gtl::native::exception &e) { msg = e.what (); }
      text (name, msg);
    };
    using gtl::native::info;
    using gtl::native::invoke;
    using gtl::native::lookup;

    // extract<T> through substitute + invoke by reflection.
    num ("ex_int", gtl::native::extract<int> (gtl::native::reflect_constant (42)));
    num ("ex_bool", gtl::native::extract<bool> (gtl::native::reflect_constant (true)));
    num ("ex_char", gtl::native::extract<char> (gtl::native::reflect_constant ('c')));
    num ("ex_double_x4",
         (long long) (gtl::native::extract<double> (gtl::native::reflect_constant (2.5)) * 4));
    text ("ex_string", gtl::native::extract<std::string> (
            invoke<info> ("reflect_constant_string", "abc")));
    // A std::meta function template called by reflection: T deduced as
    // long long from INT.
    info i42 = invoke<info> (lookup ("std::meta::reflect_constant"), 42);
    num ("ex_info_is_value", invoke<bool> ("is_value", i42)
                             && gtl::native::extract<long long> (i42) == 42);

    // A user's constexpr function: passed in as an entity token, found by
    // lookup; a static member function.
    num ("sq", invoke<int> (square, 7));
    num ("sq_lookup", invoke<int> (lookup ("lib::square"), 8));
    num ("sq_same", lookup ("lib::square") == square);
    num ("st", invoke<int> (lookup ("lib::S::st"), 1));
    // A function template: deduction from the arguments (INT is long
    // long, DOUBLE double), or substitute first.
    num ("tw", invoke<long long> (twice, 21));
    num ("tw_double_x4", (long long) (invoke<double> (twice, 1.25) * 4));
    num ("tw_short",
         invoke<int> (gtl::native::substitute (twice, { lookup ("short") }), 9));

    // Reflections as arguments: the value where the parameter is not info.
    num ("sq_value", invoke<int> (square, gtl::native::reflect_constant (5)));
    num ("sq_variable", invoke<int> (square, lookup ("lib::g")));
    num ("tw_value", invoke<int> (twice, gtl::native::reflect_constant (6)));
    num ("add_info", invoke<int> (lookup ("lib::add_info"),
                                  gtl::native::reflect_constant (4),
                                  gtl::native::reflect_constant (6)));

    // Results without a kind of their own: reflections.
    info green = invoke<info> (lookup ("lib::pick"), 1);
    num ("green_is_value", invoke<bool> ("is_value", green));
    out += "constexpr auto picked = ";
    out += green;
    out += ";";
    info made = invoke<info> (lookup ("lib::mk"), 3);
    out += "constexpr auto made = ";
    out += made;
    out += ";";
    info ref = invoke<info> (lookup ("lib::ref_g"));
    num ("ref_is_object", invoke<bool> ("is_object", ref));
    num ("ref_value", gtl::native::extract<int> (ref));
    // Pointer to char and std::string: STRING; void: NONE.
    text ("hello", invoke<std::string_view> (lookup ("lib::hello")));
    text ("str3", invoke<std::string_view> (lookup ("lib::str"), 3));
    invoke<void> (lookup ("lib::nothing"));
    tin_value none {};
    api->invoke_info (lookup ("lib::nothing").handle (), nullptr, 0, &none);
    num ("void_kind", none.kind);

    // Failures.
    error ("e_not_fn", [&] { invoke<int> (lookup ("lib::pt"), 1); });
    error ("e_deduce", [&] { invoke<int> (twice); });
    error ("e_no_match", [&] { invoke<int> (square, "seven"); });
    error ("e_arg", [&] { invoke<int> (square, lookup ("int")); });
    error ("e_not_constant",
           [&] { invoke<int> (lookup ("lib::runtime_only"), 1); });
    error ("e_throw", [&] { invoke<int> (lookup ("lib::thrower"), 1); });
    error ("e_meta_throw",
           [&] { invoke<int> (lookup ("lib::meta_thrower")); });
    error ("e_not_structural", [&] { invoke<info> (lookup ("lib::ints")); });
    error ("e_result_kind", [&] { invoke<int> (lookup ("lib::hello")); });
    error ("e_member", [&] { invoke<int> (lookup ("lib::S::mem"), 1); });
    return out;
  });
}
