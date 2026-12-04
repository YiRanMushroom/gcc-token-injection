// Wire types in native code (version 3 of the table): values of class
// types cross the boundary as lists, without layout assumptions.
#define TOKEN_INJECTION_RUNTIME
#include "macros.h"
#include "wire.hpp"

#include <string>

// \(s) for a geo3::shape s -> facts about the round trips, as constexpr
// variables and a consteval function that wire.cpp checks.
tin_result
wire_facts (const tin_api *api, tin_seq args, tin_seq *result)
{
  return gtl::native::run<3> (api, args, result, [] (gtl::native::token_sequence in) {
    using gtl::native::invoke;
    using gtl::native::lookup;
    gtl::native::token_sequence out;
    auto num = [&] (const char *name, long long v) {
      out += std::string ("constexpr long long ") + name + " = "
             + std::to_string (v) + ";";
    };
    auto text = [&] (const char *name, const std::string &v) {
      out += std::string ("constexpr const char *") + name + " = \"" + v
             + "\";";
    };
    auto error = [&] (const char *name, auto f) {
      std::string msg = "no error";
      try { f (); }
      catch (const gtl::native::exception &e) { msg = e.what (); }
      text (name, msg);
    };

    // Compile time -> native: the value token of std::meta::wire_token (s).
    geo3::shape s = gtl::native::value_of<geo3::shape> (in[0]);
    text ("s_name", s.name);
    num ("s_n", s.n);
    num ("s_type_int", s.type == lookup ("int"));
    num ("s_v", s.v.size () == 2 ? s.v[0] * 10 + s.v[1] : -1);
    text ("s_tag", std::to_string (s.t.id) + ":" + s.t.label);
    num ("s_tags", s.tags.size ());
    num ("s_w_x4", (long long) (s.w * 4));
    num ("s_ok", s.ok);
    num ("s_u", s.u);

    // Native -> compile time -> native: an argument and a result of a
    // constexpr function called by reflection.
    geo3::shape g = invoke<geo3::shape> (lookup ("geo3::grow"), s);
    text ("g_name", g.name);
    num ("g_n", g.n);
    num ("g_v", g.v.size ());
    text ("g_last_tag", g.tags.back ().label);
    num ("g_type_long", g.type == lookup ("long"));
    num ("g_count", invoke<int> (lookup ("geo3::count_tags"), g));
    // An empty vector and an empty string.
    geo3::shape e { "", 0, lookup ("void"), {}, { 0, "" }, {}, 0.0, false, 0 };
    geo3::shape e2 = invoke<geo3::shape> (lookup ("geo3::identity"), e);
    num ("e_empty", e2.name.empty () && e2.v.empty () && e2.tags.empty ()
                    && e2.type == lookup ("void"));

    // Native -> compile time: a value token in the result.
    out += "consteval geo3::shape grown () { return ";
    gtl::native::append_value (out, lookup ("geo3::shape"), g);
    out += "; }";

    // Mismatches, both directions.
    error ("e_check_in", [&] {
      invoke<int> (lookup ("geo3::take_skew"), geo3::skew { 1, 2 }); });
    error ("e_check_out", [&] {
      invoke<geo3::skew> (lookup ("geo3::make_skew")); });
    error ("e_count_in", [&] {
      invoke<int> (lookup ("geo3::take_few"), geo3::few { 1 }); });
    error ("e_count_out", [&] {
      invoke<geo3::few> (lookup ("geo3::make_few")); });
    error ("e_kind_in", [&] {
      invoke<int> (lookup ("geo3::take_kinded"), geo3::kinded { "x", 2 }); });
    error ("e_kind_out", [&] {
      invoke<geo3::kinded> (lookup ("geo3::make_kinded")); });
    error ("e_append", [&] {
      gtl::native::token_sequence t;
      gtl::native::append_value (t, lookup ("geo3::skew"), geo3::skew { 1, 2 }); });
    error ("e_not_wire", [&] {
      invoke<int> (lookup ("geo3::twice"), geo3::few { 1 }); });
    // A list for a parameter of another wire type: decoded as that type.
    error ("e_other_type", [&] {
      invoke<int> (lookup ("geo3::count_tags"), geo3::few { 1 }); });
    return out;
  });
}
