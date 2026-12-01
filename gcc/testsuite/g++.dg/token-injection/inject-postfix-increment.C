// P4380R1 §2.4 — postfix increment generated from the existing prefix increment
// This is one line of the §2.4 iterator_interface (exit-iterator-interface.C)
// on its own; the class is passed in explicitly.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <type_traits>
#include <utility>

consteval auto postfix_increment(std::meta::info cls) -> void {
  queue_injection(^^{
    constexpr auto operator++(int) -> \(cls) { auto tmp = *this; ++*this; return tmp; }
  });
}

struct C {
  int i;

  constexpr auto operator++() -> C& {
    ++i;
    return *this;
  }

  consteval { postfix_increment(^^C); }
};

static_assert(std::is_same_v<decltype(std::declval<C&>()++), C>);

int main() {
  C c{1};
  C old = c++;
  if (old.i != 1 || c.i != 2) __builtin_abort();
}
