// X2 decorators — the expression after @ may be a qualified name; ordinary lookup from the point of the declaration, no ADL
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

namespace lib {
  consteval auto one_int(std::meta::info p) -> std::meta::token_sequence {
    return ^^{ struct \(std::meta::id(identifier_of(p))) { int v; }; };
  }
  namespace detail {
    consteval auto one_int2(std::meta::info p) -> std::meta::token_sequence {
      return ^^{ class \(std::meta::id(identifier_of(p))) { int v; }; };
    }
  }
  struct Tools {
    static consteval auto member_fn(std::meta::info p) -> std::meta::token_sequence {
      return ^^{ struct \(std::meta::id(identifier_of(p))) { int v; }; };
    }
  };
}

@lib::one_int struct A { };
@::lib::detail::one_int2 class B { };
@lib::Tools::member_fn struct C { };

namespace user {
  using lib::one_int;
  @one_int struct D { };
}

static_assert(std::is_class_v<A> and std::is_class_v<B> and std::is_class_v<C> and std::is_class_v<user::D>);
static_assert(std::is_aggregate_v<A> and not std::is_aggregate_v<B>);   // B: `class`, v is private

// In a chain each name is looked up separately.
@lib::one_int @lib::detail::one_int2 struct Chain { };

// Whitespace and newlines after @ are immaterial.
@ lib::one_int struct E { };
@
  lib::one_int
  struct F { };
static_assert(sizeof(E) == sizeof(F));

// No ADL: there is no argument written at the call.
@one_int struct G { };          // { dg-error "not declared" }
