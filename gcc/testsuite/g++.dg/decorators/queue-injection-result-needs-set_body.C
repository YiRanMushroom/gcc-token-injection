// queue_injection in a decorator (every decorator returns a result): queue_injection (ts) is define_outside (ts) (right after the final declaration, in the namespace enclosing it), queue_injection (ns, ts) is define_outside (ts, ns), queue_injection (cls, ts) for the decorated class is add_members (ts, deferred); also in a token_sequence decorator and in a decorator macro
// { dg-do run }
// { dg-skip-if "needs std::meta::set_body (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

namespace other { }

// A token_sequence decorator: the declaration is replaced, the queued tokens
// follow it (they may name the final function).
consteval token_sequence twice(info f) {
  queue_injection(^^{ int call_twice() { return 2 * \id(identifier_of(f))(); } });
  return ^^{ int \id(identifier_of(f))() { return 21; } };
}

// A decorator_result decorator: keep, and the queued tokens (into the
// enclosing namespace and into another one) follow the declaration.
consteval decorator_result counted(info v) {
  queue_injection(^^{ constexpr int \id("counted_", identifier_of(v)) = 1; });
  queue_injection(^^other, ^^{ constexpr int in_other = 2; });
  return keep();
}

// queue_injection into the decorated class: add_members (deferred).
consteval decorator_result with_size(info cls) {
  queue_injection(cls, ^^{ static constexpr int size = 3; });
  return keep();
}

// A decorator macro.
consteval token_sequence noted(token_sequence, info target) {
  queue_injection(^^{ constexpr bool \id("noted_", identifier_of(target)) = true; });
  return ^^{ };
}

namespace lib {
  @twice int f();
  @counted int v = 7;
  @with_size struct S { int a; };
  @noted!() int w;
}

static_assert(lib::S::size == 3);
static_assert(lib::counted_v == 1);   // in lib, the namespace of v
static_assert(other::in_other == 2);
static_assert(lib::noted_w);

int main() {
  if (lib::f() != 21 || lib::call_twice() != 42 || lib::v != 7)
    __builtin_abort();
}
