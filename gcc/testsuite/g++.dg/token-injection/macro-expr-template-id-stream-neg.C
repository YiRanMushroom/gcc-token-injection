// Project design (milestones-r1.md M7 + M8), example: errors of the stream / arrow-function macros of macro-expr-template-id-stream.C
//
// A macro reports a misuse by throwing std::meta::exception: the
// diagnostic is "uncaught exception of type 'std::meta::exception'; 'what()':
// '...'" at the throw, with "in expansion of macro" notes for the call.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <list>
#include <meta>
#include <ranges>
#include <vector>

using seq = std::meta::token_sequence;

consteval bool is(std::meta::token t, std::meta::punctuator p) {
  return std::meta::token_kind_of(t) == std::meta::token_kind::punctuator
	 and std::meta::punctuator_of(t) == p;
}
consteval auto lambda(seq, seq args) -> seq {
  using enum std::meta::punctuator;
  for (std::size_t i = 0; i + 1 < args.size(); ++i)
    if (is(args[i], equal) and is(args[i + 1], greater))
      return ^^{ [&](auto&& \(args.subseq(0, i))) -> decltype(auto) { return (\(args.subseq(i + 2))); } };
  throw std::meta::exception("lambda!{ params => body }: no '=>' found", ^^lambda);
}
consteval auto map(seq receiver, seq args) -> seq {
  return ^^{ (\(receiver) | std::views::transform(lambda!{ \(args) })) };
}
template <template <class...> class C>
consteval auto collect_impl(seq receiver, seq) -> seq {
  return ^^{ std::ranges::to<\(^^C)>(\(receiver)) };
}
template <template <class...> class C, class R>
[[=std::meta::macro_expr(^^collect_impl<C>)]] decltype(auto) collect(R&&) = default;

void use(std::vector<int> xs) {
auto e1 = lambda!{ 42 };                                // no `=>`
auto e2 = xs.map!{ v + 1 };                             // the same, from inside map's expansion
auto e3 = xs.collect<int>!{};                           // int is not a template
auto e4 = xs.collect!{};                                // C cannot be deduced
auto e5 = xs.map<int>!{ v => v };                       // template arguments on a raw-token macro
auto ok = xs.map!{ v => v + 1 }.collect<std::list>!{};
}

// { dg-error "uncaught exception of type 'std::meta::exception'; 'what..': 'lambda!." "" { target *-*-* } 38 }
// { dg-message "in expansion of macro 'map'" "" { target *-*-* } 39 }
// { dg-error "uncaught exception of type 'std::meta::exception'; 'what..': 'lambda!." "" { target *-*-* } 28 }
// { dg-message "in expansion of macro .lambda." "" { target *-*-* } 28 }
// { dg-error "no matching function for call to 'collect<int>.std::vector<int>..'" "" { target *-*-* } 40 }
// { dg-error "type.value mismatch at argument 1 in template parameter list for 'temp" "" { target *-*-* } 40 }
// { dg-error "no matching function for call to 'collect.std::vector<int>..'" "" { target *-*-* } 41 }
// { dg-error "expected '.' after template-argument-list" "" { target *-*-* } 42 }
