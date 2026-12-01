// P4380R1 §4.1 — postfix increment; the target class is obtained from the injection context (example from P3294R2 §4.7)
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

// P4380R1 gives no way for a plain consteval block to ask for its injection
// context (hooks get the entity as an argument, macros have
// macro_expansion_context()).
// TODO(api): the closest C++26 spelling is believed to be
// access_context::current().scope() evaluated as a default argument (so that it
// is evaluated in the caller's consteval block, whose scope is the class).
// Verify against GCC's <meta> that the scope of a class-scope consteval block
// is reported as the class.
consteval auto postfix_increment(
    std::meta::info T = std::meta::access_context::current().scope()) -> void {
  queue_injection(^^{
    auto operator++(int) -> \(T) {
      auto tmp = *this;
      ++*this;
      return tmp;
    }
  });
}

struct C {
  int i;
  auto operator++() -> C& { ++i; return *this; }
  consteval { postfix_increment(); }
};

int main() {
  C c{1};
  C old = c++;
  if (old.i != 1 || c.i != 2) __builtin_abort();
}
