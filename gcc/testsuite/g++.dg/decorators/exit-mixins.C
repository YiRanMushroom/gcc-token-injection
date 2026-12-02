// X2 decorators exit — @with_mixins<A, B>, a variable template of a callable object: the class gets the prototype's members and those of A and B, copied as tokens (X1)
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>
#include <type_traits>

template <class... Mixins>
struct with_mixins_fn {
  consteval auto operator()(std::meta::info proto) const -> std::meta::token_sequence {
    std::meta::token_sequence body
      = member_specification_tokens_of(class_definition_of(proto));
    ((body += member_specification_tokens_of(class_definition_of(^^Mixins))), ...);
    return ^^{ struct \(std::meta::id(identifier_of(proto))) { \(body) }; };
  }
};
template <class... Mixins>
constexpr with_mixins_fn<Mixins...> with_mixins{};

struct Counted {
  int count = 0;
  void bump() { ++count; }
};
struct Named {
  const char* name = "none";
  const char* who() const { return name; }
};

@with_mixins<Counted, Named> struct Widget {
  int id = 7;
  int twice() const { return 2 * id; }
};

static_assert(not std::is_base_of_v<Counted, Widget>);
static_assert(std::is_same_v<decltype(Widget::count), int>);
static_assert(std::is_same_v<decltype(Widget::name), const char*>);
static_assert(nonstatic_data_members_of(^^Widget, std::meta::access_context::unchecked()).size() == 3);

// No mixins: the prototype's members only.
@with_mixins<> struct Plain { int v = 1; };
static_assert(sizeof(Plain) == sizeof(int));

int main() {
  Widget w;
  w.bump();
  w.bump();
  if (w.count != 2 or w.twice() != 14) __builtin_abort();
  w.name = "widget";
  if (w.who()[0] != 'w') __builtin_abort();
  if (Plain{}.v != 1) __builtin_abort();
}
