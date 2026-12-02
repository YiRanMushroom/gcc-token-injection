// P4380R1 §2.11 — errors in injected code point at the token inside the literal; for an identifier built with id(...), at the id call
// The two cases of §2.11.  TODO(diag): columns are not checked; the note on
// the injecting call is this project's addition (milestone M3 注入位置诊断链).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

// Case 1: a syntax error inside one literal ("VTable auto" in the paper).
struct VTable { int (*f0)(int); };

consteval auto inject_vtable_for() -> void {
  queue_injection(^^{                                   // { dg-message "injected here" }
    static inline constexpr VTable auto vtable_for = {  // { dg-error "" }
      nullptr
    };
  });
}

struct A {
  consteval { inject_vtable_for(); }
};

// Case 2: syntactically fine, but an identifier made by id() is wrong
// ("q" instead of "p"): the error points at the id(...) call that made it.
consteval auto inject_forwarder() -> void {
  auto params = std::meta::list_builder(^^{ , });
  auto args = std::meta::list_builder(^^{ , });
  for (int k = 0; k < 1; ) {
    params += ^^{ int \(std::meta::id("p", k)) };
    auto pN = std::meta::id("q", k++);                  // { dg-error "" }
    args += ^^{ \(pN) };
  }
  queue_injection(^^{                                   // { dg-message "injected here" }
    int forward(\(params)) { return (\(args)); }
  });
}

struct B {
  consteval { inject_forwarder(); }
};

// The same sequence printed first, as §2.11 does to find the cause.
// TODO(api): std::constexpr_print_str is P2758; display_string_of spacing is by
// example only.
consteval auto inject_printed() -> void {
  auto bad = ^^{ int twice(int p0) { return q0 + q0; } };   // { dg-error "" }
  std::constexpr_print_str(display_string_of(bad));                 // { dg-message "q0" }
  queue_injection(bad);                                     // { dg-message "injected here" }
}

struct C {
  consteval { inject_printed(); }
};
