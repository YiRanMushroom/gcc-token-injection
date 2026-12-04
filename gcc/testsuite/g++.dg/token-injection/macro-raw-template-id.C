// name<template-args>!(...) of a raw-token macro template: the function
// template is found by ordinary lookup, the template arguments are given
// explicitly (no deduction for macros), then the macro is called like any
// raw-token macro; also at namespace scope, as a declaration.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

namespace lib
{
  // The macro gets the type as a constant (^^T) before making tokens.
  template <class T>
  consteval seq
  declare_size (seq, seq args)
  {
    if (!std::meta::is_class_type (^^T))
      throw std::meta::exception ("not a class", ^^T);
    return ^^{ constexpr std::size_t \(args) = sizeof (\(^^T)); };
  }

  template <int N>
  consteval seq
  times (seq, seq args)
  { return ^^{ (\(args)) * \(std::meta::reflect_constant (N)) }; }

  template <class T, class U>
  consteval seq
  two (seq, seq)
  { return ^^{ 0 }; }

  template <class T, class U = int>
  consteval seq
  defaulted (seq, seq)
  { return ^^{ sizeof (\(^^T)) + sizeof (\(^^U)) }; }
}

struct point { int x, y; };

// At namespace scope, as a declaration.
lib::declare_size<point>!(point_size);
static_assert (point_size == 2 * sizeof (int));

// In an expression; a defaulted template parameter may be left out.
static_assert (lib::times<3>!(14) == 42);
static_assert (lib::defaulted<char>!() == 1 + sizeof (int));

void
f ()
{
  lib::declare_size<point>!(local_size);
  static_assert (local_size == point_size);
}

// Not a macro: a < b > !(c) is still a comparison.
constexpr int a = 1, b = 2, c = 0;
static_assert ((a < b > !(c)) == false);
constexpr bool g = a < b > !c;
static_assert (!g);

// Errors.
lib::declare_size<42>!(bad1);          // { dg-error "no matching function" }
// { dg-error "type/value mismatch" "" { target *-*-* } .-1 }
lib::declare_size<int>!(bad2);         // { dg-error "not a class" }
int bad3 = lib::two<int>!();           // { dg-error "every template argument of a macro template is given explicitly" }
// { dg-prune-output "uncaught exception" }
