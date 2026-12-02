// X2 decorators exit — a derive-like @with_eq: re-emits the class as written (declaration_tokens_of) and appends an operator== over its data members
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

consteval auto with_eq(std::meta::info cls) -> std::meta::token_sequence {
  auto name = std::meta::id(identifier_of(cls));
  auto cmp = std::meta::list_builder(^^{ and });
  for (auto m : nonstatic_data_members_of(cls, std::meta::access_context::unchecked())) {
    auto mn = std::meta::id(identifier_of(m));
    cmp += ^^{ a.\(mn) == b.\(mn) };
  }
  return ^^{
    \(declaration_tokens_of(cls))
    constexpr bool operator==(const \(name)& a, const \(name)& b) {
      return \(cmp);
    }
  };
}

@with_eq struct P {
  int x;
  int y;
  constexpr int sum() const { return x + y; }
};

static_assert(P{1, 2} == P{1, 2});
static_assert(P{1, 2} != P{2, 1});
static_assert(P{3, 4}.sum() == 7);

namespace geo {
  @with_eq struct Line : P { int z = 0; };
}
static_assert(geo::Line{{1, 2}, 3} == geo::Line{{1, 2}, 3});

int main() {
  P a{5, 6}, b{5, 6};
  if (not (a == b) or a.sum() != 11) __builtin_abort();
}
