// X2 decorators exit — @logged on a function: the written function is the prototype (in a reserved namespace); the decorator re-emits its body under a reserved name and defines the function as a wrapper that logs each call
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>
#include <cstdio>

consteval auto logged(std::meta::info f) -> std::meta::token_sequence {
  auto name = std::meta::id(identifier_of(f));
  auto impl = std::meta::id("__logged_", identifier_of(f));
  auto params = std::meta::list_builder(^^{ , });
  auto args = std::meta::list_builder(^^{ , });
  for (auto p : parameters_of(f)) {
    auto pn = std::meta::id(identifier_of(p));
    params += ^^{ \(type_of(p)) \(pn) };
    args += ^^{ \(pn) };
  }
  return ^^{
    static \(return_type_of(f)) \(impl)(\(params))
      \(body_tokens_of(function_body_of(f)))
    \(return_type_of(f)) \(name)(\(params)) {
      std::printf("call %s\n", \(std::meta::str_lit(identifier_of(f))));
      return \(impl)(\(args));
    }
  };
}

int calls = 0;

@logged int compute(int x, int y) {
  ++calls;
  return x * y + 1;
}

// The decorator applies only to the declaration it precedes: this overload
// is an ordinary function.
int compute(double) { return -1; }

// A declaration without a body can be decorated too; the decorator sees
// the parameters.
consteval auto count_params(std::meta::info f) -> std::meta::token_sequence {
  return ^^{
    \(declaration_tokens_of(f))
    constexpr int \(std::meta::id(identifier_of(f), "_arity")) = \(parameters_of(f).size());
  };
}
@count_params int later(int, char, long);
static_assert(later_arity == 3);
int later(int a, char b, long c) { return a + b + c; }

int main() {
  if (compute(6, 7) != 43 or calls != 1) __builtin_abort();
  if (compute(2.0) != -1 or calls != 1) __builtin_abort();
  if (__logged_compute(1, 1) != 2 or calls != 2) __builtin_abort();
  if (later(1, 2, 3) != 6) __builtin_abort();
}
// { dg-output "call compute" }
