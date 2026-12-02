// -fdump-lang-injection (IMPLEMENTATION_NOTES, "Dumps"): a record per
// decorator run and per metafunction run by the work queue (with its
// round) or as on_finalize / on_instantiation; one level deeper, what the
// evaluation did (annotate, deannotate, remove, add_base, set_body,
// set_initializer, queue_injection) and the operations the result
// returned; decorator macros.
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass -fdump-lang-injection" }

#include <meta>

using std::meta::info;
using namespace std::meta;

struct Base { };

consteval void fin (info) { }
consteval void check (info) { }
consteval void derived_hook (info) { }
consteval void inst_hook (info c) { queue_injection (c, ^^{ int from_hook; }); }

consteval decorator_result base_dec (info) { return on_derived (^^derived_hook); }
@base_dec struct B0 { };

consteval decorator_result change (info c)
{
  annotate (c, reflect_constant (7));
  deannotate (c, reflect_constant (1));
  add_base (c, ^^Base);
  for (info m : members_of (c, access_context::unchecked ()))
    if (has_identifier (m) && identifier_of (m) == "y")
      remove (m);
  queue_injection (c, ^^{ double q; });
  return add_members (^^{ int z = \(1 + 2); })
	 .with_next (define_outside (^^{ int outside () { return 1; } }))
	 .with_next (on_finalize (^^fin))
	 .with_next (on_class_completing (^^check));
}

consteval decorator_result rebody (info f)
{
  set_body (f, ^^{ { return 7; } });
  return keep ();
}

consteval decorator_result reinit (info m)
{
  set_initializer (m, ^^{ = 99 });
  return keep ();
}

consteval std::meta::token_sequence tagged (std::meta::token_sequence, info)
{
  return ^^{ [[maybe_unused]] };
}

@change @tagged() struct [[=1]] D : B0 {
  int x;
  int y;
  @rebody int f () { return 1; }
  @reinit int m = 1;
};

consteval decorator_result on_inst (info) { return on_instantiation (^^inst_hook); }

@on_inst template<class T>
struct W { T t; };

W<int> w;

// Member decorators run first, in declaration order.
// { dg-final { scan-lang-dump {\n#[0-9]+ decorator rebody -> D::f at [^\n]*:60:3\n  #[0-9]+ set_body rebody -> D::f at [^\n]*:42:12\n    \| \{\n    \|   return 7;\n    \| \}\n  #[0-9]+ op:keep rebody -> D::f at [^\n]*:60:3\n} "injection" } }
// { dg-final { scan-lang-dump {\n#[0-9]+ decorator reinit -> D::m at [^\n]*:61:3\n  #[0-9]+ set_initializer reinit -> D::m at [^\n]*:48:19\n    \| = 99\n} "injection" } }
// { dg-final { scan-lang-dump {\n#[0-9]+ macro:decorator tagged -> D at [^\n]*:57:10\n  \| \[\[maybe_unused\]\]\n} "injection" } }
// { dg-final { scan-lang-dump {\n#[0-9]+ decorator change -> D at [^\n]*:57:1\n  #[0-9]+ annotate change -> D at [^\n]*:27:12\n    \| \[\[=7\]\]\n  #[0-9]+ deannotate change -> D at [^\n]*:28:14\n    \| \[\[=1\]\]\n  #[0-9]+ add_base change -> D at [^\n]*:29:12\n    \| public Base\n  #[0-9]+ remove change -> D::y at [^\n]*:32:14\n    \| int D::y\n  #[0-9]+ queue_injection change -> D at [^\n]*:33:19\n    \| double q;\n  #[0-9]+ op:add_members change -> D at [^\n]*:57:1\n    \| int z = 3 /\*value\*/;\n  #[0-9]+ op:define_outside change -> D at [^\n]*:57:1\n    \| int outside \(\) \{\n    \|   return 1;\n    \| \}\n  #[0-9]+ op:on_finalize fin -> D at [^\n]*:57:1\n  #[0-9]+ op:on_class_completing check -> D at [^\n]*:57:1\n} "injection" } }
// The work queue: on_class_completing, on_derived of the base, round 1.
// { dg-final { scan-lang-dump {\n#[0-9]+ hook:on_class_completing check -> D at [^\n]*:57:1 round 1\n} "injection" } }
// { dg-final { scan-lang-dump {\n#[0-9]+ hook:on_derived derived_hook -> D at [^\n]*:23:1 round 1\n} "injection" } }
// { dg-final { scan-lang-dump {\n#[0-9]+ hook:on_finalize fin -> D at [^\n]*:57:1\n} "injection" } }
// { dg-final { scan-lang-dump {\n#[0-9]+ decorator on_inst -> W at [^\n]*:66:1\n  #[0-9]+ op:on_instantiation inst_hook -> W at [^\n]*:66:1\n} "injection" } }
// { dg-final { scan-lang-dump {\n#[0-9]+ hook:on_instantiation inst_hook -> W<int> at [^\n]*:66:1\n  #[0-9]+ queue_injection inst_hook -> W<int> at [^\n]*:20:53\n    \| int from_hook;\n} "injection" } }
