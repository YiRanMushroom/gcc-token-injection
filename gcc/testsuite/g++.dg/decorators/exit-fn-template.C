// X2 decorators round 2 exit — template <class T> @logged T twice(T): each specialization selected by overload resolution is transformed once (decorator after the template-head); the transformed function logs the call
// { dg-do run }
// { dg-skip-if "needs std::meta::set_body (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>
#include <string_view>
#include <cstdio>

// The name of a function or of the template a specialization comes from
// (P2996: a specialization has template arguments, hence no identifier).
consteval std::string_view name_of(std::meta::info f) {
  return has_template_arguments(f) ? identifier_of(template_of(f)) : identifier_of(f);
}

consteval auto logged(std::meta::info f) -> std::meta::token_sequence {
  auto name = std::meta::id(name_of(f));
  auto impl = std::meta::id("__logged_", name_of(f));
  auto params = std::meta::list_builder(^^{ , });
  auto args = std::meta::list_builder(^^{ , });
  for (auto p : parameters_of(f)) {
    auto pn = std::meta::id(identifier_of(p));
    params += ^^{ \(type_of(p)) \(pn) };
    args += ^^{ \(pn) };
  }
  auto ty = display_string_of(type_of(parameters_of(f)[0]));
  return ^^{
    static \(return_type_of(f)) \(impl)(\(params))
      \(body_tokens_of(function_body_of(f)))
    \(return_type_of(f)) \(name)(\(params)) {
      std::printf("call %s with %s\n", \(std::meta::str_lit(name_of(f))),
		  \(std::meta::str_lit(ty)));
      return \(impl)(\(args));
    }
  };
}

int calls = 0;

template <class T>
@logged T twice(T x) {
  T r = x + x;          // the template parameter name is bound in the result
  ++calls;
  return r;
}

int main() {
  if (twice(21) != 42) __builtin_abort();
  if (twice(1.25) != 2.5) __builtin_abort();
  if (twice(4) != 8) __builtin_abort();          // the int specialization again: transformed once
  if (twice<long>(3) != 6L) __builtin_abort();
  if (calls != 4) __builtin_abort();
  // The address of a specialization is the transformed function of the
  // same type; an explicit instantiation instantiates it.
  int (*p)(int) = &twice<int>;
  if (p(5) != 10 or calls != 5) __builtin_abort();
}
template short twice<short>(short);
// { dg-output "call twice with int\[^\n\]*\n" }
// { dg-output "call twice with double\[^\n\]*\n" }
// { dg-output "call twice with int\[^\n\]*\n" }
// { dg-output "call twice with long int\[^\n\]*\n" }
// { dg-output "call twice with int" }
