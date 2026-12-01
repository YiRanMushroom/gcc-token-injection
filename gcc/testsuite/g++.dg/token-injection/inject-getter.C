// P4380R1 §2 — the make_getter example: queue a member function into a class body (old plan §3.1 example, new spelling)
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>
#include <type_traits>

consteval auto make_getter(std::string_view name, std::meta::info type)
    -> std::meta::info {
  return ^^{
    auto \(std::meta::id("get_", name))() const -> \(type) const& {
      return \(std::meta::id("m_", name));
    }
  };
}

struct S {
  int m_x;
  consteval { queue_injection(make_getter("x", ^^int)); }
};

static_assert(std::is_same_v<decltype(&S::get_x), int const& (S::*)() const>);

int main() {
  S s{42};
  if (s.get_x() != 42) __builtin_abort();
  if (&s.get_x() != &s.m_x) __builtin_abort();
}
