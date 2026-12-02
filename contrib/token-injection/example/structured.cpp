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
  using namespace tin::typed;
  return tin::run (api, args, result, [] (tin::token_sequence in) {
    if (in.size () != 1 || !in[0].entity ())
      throw tin::exception ("describe_fields: expected \\(^^C)");
    class_type cls = handle (in[0].entity ()).into<class_type> ();

    std::vector<data_member> fields = cls.get_data_members ();
    tin::token_sequence out;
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
  return tin::run<99> (api, args, result, [] (tin::token_sequence in) {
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
// tin::invoke, as constexpr variables that v2.cpp checks.
tin_result
v2_facts (const tin_api *api, tin_seq args, tin_seq *result)
{
  return tin::run<2> (api, args, result, [] (tin::token_sequence in) {
    tin::info cls = in[0].entity ();   // a class with a private member
    tin::info spec = in[1].entity ();  // a template specialization
    tin::info en = in[2].entity ();    // an enumeration
    tin::info der = in[3].entity ();   // a class with one base
    tin::token_sequence out;
    auto num = [&] (const char *name, long long v) {
      out += std::string ("constexpr long long ") + name + " = "
             + std::to_string (v) + ";";
    };
    std::vector<tin::info> dm = tin::nonstatic_data_members_of (cls);
    num ("n_fields", dm.size ());
    num ("first_public", tin::is_public (dm[0]));
    num ("second_private", tin::is_private (dm[1]));
    // Unique handles: the same reflection, the same handle.
    num ("same_type_handle", tin::type_of (dm[0]) == tin::type_of (dm[0]));
    num ("same_members", tin::members_of (cls) == tin::members_of (cls));
    // Access contexts: native_call is called in a function that has no
    // access to the private member.
    num ("n_unchecked", tin::invoke<std::vector<tin::info>> (
           "nonstatic_data_members_of", cls).size ());
    num ("n_unprivileged", tin::invoke<std::vector<tin::info>> (
           "nonstatic_data_members_of", cls,
           tin::access::unprivileged).size ());
    num ("n_current", tin::invoke<std::vector<tin::info>> (
           "nonstatic_data_members_of", cls, tin::access::current).size ());
    num ("size", tin::size_of (cls));
    num ("n_targs", tin::template_arguments_of (spec).size ());
    num ("n_enumerators", tin::enumerators_of (en).size ());
    num ("n_bases", tin::bases_of (der).size ());
    num ("has_dmi", tin::has_default_member_initializer (dm[1]));
    // A template from its specialization, substituted again: the same.
    num ("resubstituted",
         tin::substitute (tin::template_of (spec),
                          tin::template_arguments_of (spec)) == spec);
    // A std::meta::exception comes back as a message.
    std::string msg;
    try { tin::template_of (cls); }
    catch (const tin::exception &e) { msg = e.what (); }
    out += "constexpr const char *template_of_error = \"" + msg + "\";";
    // lookup by qualified name: the same handles as the entity tokens.
    tin::info p = in[4].entity ();     // geo2::P
    num ("lookup_same", tin::lookup ("geo2::P") == p
                        && tin::lookup ("::geo2::P") == p);
    num ("lookup_global",
         tin::lookup ("::") == tin::parent_of (tin::parent_of (p)));
    num ("lookup_template", tin::lookup ("S") == tin::template_of (spec));
    std::string lmsg;
    try { tin::lookup ("geo2::nope"); }
    catch (const tin::exception &e) { lmsg = e.what (); }
    out += "constexpr const char *lookup_error = \"" + lmsg + "\";";
    // member_offset as bits, source_location as "file:line:column".
    num ("c_offset_bits",
         tin::offset_of (tin::nonstatic_data_members_of (p)[1]));
    out += "constexpr const char *cls_location = \""
           + std::string (tin::source_location_of (cls)) + "\";";
    // The type of the first member, as an entity token.
    out += "using first_type = ";
    out += tin::type_of (dm[0]);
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
  return tin::run<2> (api, args, result, [] (tin::token_sequence in) {
    std::string lit (in[0].spelling ().value_or (""));
    if (lit.size () < 2 || lit.front () != '"')
      throw tin::token_error (in[0], "read_text: expected a string literal");
    std::string path = lit.substr (1, lit.size () - 2);
    std::ifstream f (path, std::ios::binary);
    if (!f)
      throw tin::token_error (in[0], "read_text: cannot open " + path);
    tin::depend_on_file (path);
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
    tin::token_sequence seq;
    seq += out;
    return seq;
  });
}
