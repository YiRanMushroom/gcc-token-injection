// project extension X1 — exit example, without injection: take a function's body and default arguments and wrap the body in logging as the text of another function
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-reflections" }

#include <meta>
#include <string_view>

int compute(int x, int y = 10) { int r = x * y; return r + 1; }

consteval std::meta::token_sequence logged(std::meta::info fn, std::string_view name) {
  std::meta::list_builder params(^^{ , });
  for (auto p : parameters_of(fn)) {
    auto one = ^^{ \(type_of(p)) \(std::meta::id(identifier_of(p))) };
    if (has_default_argument(p))
      one += ^^{ = \(default_argument_of(p)) };
    params += one;
  }
  return ^^{
    \(return_type_of(fn)) \(std::meta::id(name))(\(params)) {
      log_enter(\(std::meta::str_lit(identifier_of(fn))));
      struct guard { ~guard() { log_exit(); } } g;
      \(body_tokens_of(function_body_of(fn)))
    }
  };
}

consteval { std::constexpr_print_str(display_string_of(logged(^^compute, "compute_logged"))); }
// { dg-message "constexpr message: ..int compute_logged...int x ?, ..int y = 10. . log_enter..compute..; struct guard . ~guard.. . log_exit..; . . g; . int r = x . y; return r . 1; . ." "" { target *-*-* } .-1 }
