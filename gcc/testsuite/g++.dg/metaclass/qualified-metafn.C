// project extension (milestones-r1.md X2) — the name in parentheses may be qualified; ordinary lookup from the point of the class definition
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

namespace lib {
  consteval auto one_int(std::meta::info) -> std::meta::token_sequence { return ^^{ int v; }; }
  namespace detail {
    consteval auto one_int2(std::meta::info) -> std::meta::token_sequence { return ^^{ int v; }; }
  }
  struct Tools {
    static consteval auto member_fn(std::meta::info) -> std::meta::token_sequence { return ^^{ int v; }; }
  };
}

struct(lib::one_int) A { };
class(::lib::detail::one_int2) B { };
struct(lib::Tools::member_fn) C { };

namespace user {
  using lib::one_int;
  struct(one_int) D { };
}

static_assert(std::is_class_v<A> and std::is_class_v<B> and std::is_class_v<C> and std::is_class_v<user::D>);
static_assert(std::is_aggregate_v<A> and not std::is_aggregate_v<B>);   // B: `class`, v is private

// In a chain each name is looked up separately.
struct(lib::one_int, lib::detail::one_int2) Chain { };

// Whitespace between the keyword and `(` is immaterial.
struct (lib::one_int) E { };
struct
  ( lib::one_int )
  F { };
static_assert(sizeof(E) == sizeof(F));

// No ADL: there is no argument written at the call.
struct(one_int) G { };          // { dg-error "" }
