// Native metafunctions with the structured interface.
#include "macros.h"
#include "token_injection_native.hpp"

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
