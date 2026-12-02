// X2 decorators round 3 exit (ported to set_body, open-entity) — member
// function templates with the decorator after the template-head: the
// decorator runs once on each specialization when it is first used and
// wraps its body (also a member template of a class template).  The parts
// that need a signature change or set_initializer on a static data member
// template specialization are in exit-member-template-needs-remove.C.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>
#include <string_view>
#include <cstdio>

using namespace std::meta;

consteval std::string_view name_of(info f) {
  return has_template_arguments(f) ? identifier_of(template_of(f)) : identifier_of(f);
}

// Logs each call of the member, then runs the written body.
consteval decorator_result logged(info f) {
  auto ty = display_string_of(type_of(parameters_of(f)[0]));
  auto old = body_tokens_of(function_body_of(f));
  set_body(f, ^^{ {
    std::printf("call %s with %s\n", \(str_lit(name_of(f))), \(str_lit(ty)));
    \tokens(old)
  } });
  return keep();
}

struct Calc {
  int base = 10;

  template <class T>
  @logged T add(T x) const { return base + x; }
};

// A member template of a class template.
template <class U>
struct Holder {
  U held;
  template <class T>
  @logged T plus(T x) const { return held + x; }
};

int main() {
  Calc c;
  int a = c.add(5);
  double b = c.add(2.5);
  std::printf("add: %d %.1f\n", a, b);
  if (a != 15 or b != 12.5)
    __builtin_abort();
  Holder<int> hold{1};
  if (hold.plus(2L) != 3L) __builtin_abort();
}
// { dg-output "call add with int\[^\n\]*\n" }
// { dg-output "call add with double\[^\n\]*\n" }
// { dg-output "add: 15 12.5\[^\n\]*\n" }
// { dg-output "call plus with long int" }
