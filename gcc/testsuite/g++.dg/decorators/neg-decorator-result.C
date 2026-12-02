// Structured decorator results: errors.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval decorator_result members(info) { return add_members(^^{ int y; }); }
@members int f(); // { dg-error "'add_members' applies to the definition of a class" }

consteval decorator_result bad_then(info) { return redefine(^^{ int z; }); }
consteval decorator_result run_bad(info) { return then(^^bad_then); }
@run_bad int g(); // { dg-error "may return only 'keep', 'define_outside' and 'then'" }
