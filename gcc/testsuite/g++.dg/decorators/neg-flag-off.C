// X2 decorators — @ is only a token with -fmetaclass; without it, it is the stray character it always was
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-injection" }

#include <meta>

consteval auto keep(std::meta::info p) -> std::meta::token_sequence { return ^^{ int v; }; }

@keep struct S { };              // { dg-error "stray .@.|does not name a type" }
