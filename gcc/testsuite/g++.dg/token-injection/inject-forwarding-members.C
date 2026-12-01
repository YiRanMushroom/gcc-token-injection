// P4380R1 §2.1 — build parameter and argument lists piecewise with list_builder, optional `const` token (example from P3294R2 §4.11)
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// Uses std::meta::list_builder and std::meta::id from M2.
// { dg-do run { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>
#include <type_traits>

consteval auto tokens_for(std::meta::info mem) -> std::meta::info {
  // M2: std::meta::list_builder params(^^{ , }), args(^^{ , });
  auto params = ^^{ }, args = ^^{ };
  int k = 0;
  for (auto param : parameters_of(mem)) {
    auto sep = k ? ^^{ , } : ^^{ };
    auto pN = std::meta::id("p", k++);
    params = ^^{ \(params) \(sep) \(type_of(param)) \(pN) };
    args = ^^{ \(args) \(sep) \(pN) };
  }

  // the trailing const for the member function: one token or none
  auto quals = is_const(type_of(mem)) ? ^^{ const } : ^^{ };

  auto name = std::meta::id(identifier_of(mem));
  return ^^{
    auto \(name)(\(params)) \(quals) -> \(return_type_of(mem))
    {
      return impl.\(name)(\(args));
    }
  };
}

struct Impl {
  int f(char x, double y) { return x + static_cast<int>(y); }
  void g(int* q) const { *q = 7; }
};

struct Wrapper {
  Impl impl;
  consteval {
    for (auto mem : members_of(^^Impl, std::meta::access_context::unchecked())) {
      if (is_function(mem) && !is_special_member_function(mem) && has_identifier(mem))
        queue_injection(tokens_for(mem));
    }
  }
};

static_assert(std::is_same_v<decltype(&Wrapper::f), int (Wrapper::*)(char, double)>);
static_assert(std::is_same_v<decltype(&Wrapper::g), void (Wrapper::*)(int*) const>);

int main() {
  Wrapper w;
  if (w.f(1, 2.0) != 3) __builtin_abort();
  int v = 0;
  const Wrapper cw{};
  cw.g(&v);
  if (v != 7) __builtin_abort();
}
