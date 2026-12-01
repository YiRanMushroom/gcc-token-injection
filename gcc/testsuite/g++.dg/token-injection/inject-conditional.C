// P4380R1 §2.4 — conditional injection decided by ordinary `if` (the enable_if idea of P3294R2 §4.7, non-template form)
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

consteval void maybe_type(bool b, std::meta::info t) {
  if (b) {
    queue_injection(^^{ using type = \(t); });
  }
}

struct Yes { consteval { maybe_type(true, ^^int); } };
struct No  { consteval { maybe_type(false, ^^int); } };

template <class T> concept has_type = requires { typename T::type; };
static_assert(has_type<Yes>);
static_assert(!has_type<No>);
static_assert((^^Yes::type != ^^int) && dealias(^^Yes::type) == ^^int);

// §2.4 style: start from a fixed sequence and append optional pieces with +=.
consteval void members(bool with_extra) {
  auto ts = ^^{ static constexpr int base = 1; };
  if (with_extra) {
    ts = __builtin_token_concat (ts, ^^{ static constexpr int extra = base + 1; });
  }
  queue_injection(ts);
}
struct With    { consteval { members(true); } };
struct Without { consteval { members(false); } };
template <class T> concept has_extra = requires { T::extra; };
static_assert(has_extra<With> && With::extra == 2);
static_assert(!has_extra<Without> && Without::base == 1);
