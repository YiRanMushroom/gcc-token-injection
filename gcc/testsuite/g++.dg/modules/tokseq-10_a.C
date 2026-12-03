// Macros in templates, round 3: a function template with a deferred
// region, defined in a module interface and instantiated by an importer.
// The region uses an exported name, a name with module linkage, and macros
// of the module (exported and not).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro" }

module;
#include <meta>
export module mt10;
// { dg-module-cmi mt10 }
using seq = std::meta::token_sequence;
export namespace pm { consteval seq m(seq r, seq a) { return ^^{ (\(a)) }; } }
consteval seq hid(seq r, seq a) { return ^^{ (40 + \(a)) }; }
export consteval seq pub(seq r, seq a) { return ^^{ (50 + \(a)) }; }
export struct P { friend consteval seq pm::m(seq, seq); int v = 1; };
export int ex(int x) { return x + 1; }
int internal(int x) { return x * 10; }
// (a) an exported name in a deferred region
export template <class T> int fa(T t) { return t.m!(ex(1)); }
// (b) a name with module linkage in a deferred region
export template <class T> int fb(T t) { return t.m!(internal(2)); }
// (c) a macro of the module that is not exported, and one that is
export template <class T> int fc(T t) { return t.m!(hid!(2)); }
export template <class T> int fd(T t) { return t.m!(pub!(2)); }
// (d) a call that does not depend on a template parameter waits too
export template <class T> int fe(T t) { return hid!(3) + t.v - 1; }
// (e) lookup as of the start of the region, in the module
int late(long) { return 1; }
export template <class T> int ff(T t) { return t.m!(late(0)); }
int late(int) { return 2; }
