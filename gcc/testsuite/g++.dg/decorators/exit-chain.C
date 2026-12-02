// X2 decorators exit — @value_check @value: value runs first; value_check checks its output and re-emits it unchanged (declaration_tokens_of of the intermediate prototype)
// { dg-do run }
// { dg-skip-if "needs std::meta::remove (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>
#include <compare>
#include <type_traits>

consteval auto value(std::meta::info proto) -> std::meta::token_sequence {
  auto ctx = std::meta::access_context::unchecked();
  auto name = std::meta::id(identifier_of(proto));
  std::meta::token_sequence data = ^^{ };
  std::meta::token_sequence getters = ^^{ };
  auto params = std::meta::list_builder(^^{ , });
  auto inits = std::meta::list_builder(^^{ , });
  for (auto m : nonstatic_data_members_of(proto, ctx)) {
    auto id = std::meta::id(identifier_of(m));
    auto member = std::meta::id(identifier_of(m), "_");
    data += ^^{ \(type_of(m)) \(member); };
    getters += ^^{ constexpr const \(type_of(m))& \(id)() const { return \(member); } };
    params += ^^{ \(type_of(m)) \(id) };
    inits += ^^{ \(member)(\(id)) };
  }
  return ^^{ struct \(name) {
  private:
    \(data)
  public:
    constexpr \(name)(\(params)) : \(inits) {}
    \(getters)
    constexpr bool operator==(const \(name)&) const = default;
    constexpr auto operator<=>(const \(name)&) const = default;
  }; };
}

// Asserts that its input is a value class (comparable, every data member
// private) and re-emits the input unchanged.
consteval auto value_check(std::meta::info proto) -> std::meta::token_sequence {
  auto ctx = std::meta::access_context::unchecked();
  bool eq = false;
  for (auto m : members_of(proto, ctx))
    if (is_operator_function(m) and operator_of(m) == std::meta::operators::op_equals_equals)
      eq = true;
  if (not eq)
    throw "value_check: no operator==";
  for (auto m : nonstatic_data_members_of(proto, ctx))
    if (not is_private(m))
      throw "value_check: public data member";
  return declaration_tokens_of(proto);
}

@value_check @value struct Money {
  long cents;
  int currency;
};

static_assert(std::is_constructible_v<Money, long, int>);
static_assert(Money(150, 1).cents() == 150);
static_assert(Money(1, 1) < Money(2, 1));
static_assert(identifier_of(^^Money) == "Money");

int main() {
  Money m(250, 978);
  if (m.cents() != 250 or m.currency() != 978 or m != Money(250, 978))
    __builtin_abort();
}
