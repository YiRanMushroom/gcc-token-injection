// project extension (milestones-r1.md X2) — class(metafn) is only recognised with -fmetaclass
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-injection" }

#include <meta>

consteval auto keep(std::meta::info) -> std::meta::token_sequence { return ^^{ int v; }; }

struct(keep) S { };              // { dg-error "" }
