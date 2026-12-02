// X2 decorators exit — @m using T = ...;: the alias is a prototype; the decorator re-emits it and adds a second alias
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

consteval auto with_pointer(std::meta::info a) -> std::meta::token_sequence {
  if (not is_type_alias(a))
    throw "not an alias";
  auto name = std::meta::id(identifier_of(a));
  return ^^{
    \(declaration_tokens_of(a))
    using \(std::meta::id(identifier_of(a), "_ptr")) = \(name)*;
  };
}

@with_pointer using Index = int;
static_assert(std::is_same_v<Index, int>);
static_assert(std::is_same_v<Index_ptr, int*>);

// The decorator sees what the alias stands for.
consteval auto widen(std::meta::info a) -> std::meta::token_sequence {
  auto name = std::meta::id(identifier_of(a));
  if (dealias(a) == ^^int)
    return ^^{ using \(name) = long; };
  return ^^{ using \(name) = \(dealias(a)); };
}
@widen using Count = int;
@widen using Ratio = double;
static_assert(std::is_same_v<Count, long> and std::is_same_v<Ratio, double>);

struct S {
  @with_pointer using Member = char;
};
static_assert(std::is_same_v<S::Member_ptr, char*>);

int main() {
  Index i = 3;
  Index_ptr p = &i;
  Count c = 1L << 40;
  if (*p != 3 or c >> 40 != 1) __builtin_abort();
}
