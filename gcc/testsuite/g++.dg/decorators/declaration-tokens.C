// X2 decorators — std::meta::declaration_tokens_of(info): the tokens of a decorated prototype's declaration as written after its decorators (class-head and body with the `;`, a function declaration or definition, an alias-declaration); it throws for anything else
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using seq = std::meta::token_sequence;

// Re-emits the declaration and records its tokens as a string.
consteval auto record(std::meta::info p) -> seq {
  auto t = declaration_tokens_of(p);
  return ^^{
    \(t)
    constexpr const char* \(std::meta::id(identifier_of(p), "_text")) = \(std::meta::display_string_of(t));
  };
}

constexpr bool same(const char* a, const char* b) {
  while (*a and *a == *b) { ++a; ++b; }
  return *a == *b;
}

struct B0 { };
@record struct S : private B0 { int x = 1; } s_obj;
static_assert(same(S_text, "struct S : private B0 { int x = 1; } s_obj;"));

@record int f(int a, int b = 2) { return a + b; }
static_assert(same(f_text, "int f(int a, int b = 2) { return a + b; }"));

@record int g(int);
static_assert(same(g_text, "int g(int);"));

@record using Alias = const int*;
static_assert(same(Alias_text, "using Alias = const int*;"));

// An intermediate prototype's declaration is the previous decorator's
// result.
consteval auto rename_member(std::meta::info p) -> seq {
  return ^^{ struct \(std::meta::id(identifier_of(p))) { long y; }; };
}
@record @rename_member struct T { int x; };
static_assert(same(T_text, "struct T { long y; };"));

// Not a decorated prototype: throws.
struct Plain { };
consteval bool throws(std::meta::info r) {
  try { declaration_tokens_of(r); } catch (std::meta::exception&) { return true; }
  return false;
}
static_assert(throws(^^Plain) and throws(^^int) and throws(^^S) and throws(^^throws));
