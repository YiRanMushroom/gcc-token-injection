// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro" }

#include <meta>
import tokseq;

struct S { int v; };
// An operator macro of the importer, selected in the module's templates.
struct Z { int v; };
consteval seq zinc(seq r, seq) { return ^^{ \(r).v + 100 }; }
[[=std::meta::macro_expr(^^zinc)]] decltype(auto) operator++(Z, int) = default;

// Constants read from the CMI.
static_assert(answer_tokens == ^^{ 6 * 7 });
static_assert(answer_tokens.size() == 3);
static_assert(holder{}.ts == ^^{ 1 + 2 });
static_assert(answer!() == 42);
static_assert(plus1!(2) * 3 == 5);		// spliced: (2) + 1 * 3
static_assert(from_holder!() * 2 == 5);
typed!();
static_assert(typed_var == 42);

// Waiting calls of the module's templates.
static_assert(waiting(S{4}) == 5);
static_assert(vof(S{7}) == 14);
static_assert(box<S>{S{3}}.w == 4);

// Operator sites: no macro, a macro of the module, a macro of the
// importer.  With the mark the statement is parsed again: a.v + 1 * 2.
static_assert(twice_inc(5) == 20);
static_assert(twice_inc(W{5}) == 5 + 1 * 2 + 10);
static_assert(twice_inc(Z{5}) == 5 + 100 * 2 + 10);
static_assert(ops<int>::run(1) == 2 * 1 + 2 * 2);
static_assert(ops<W>::run(W{5}) == 2 * (5 + 1 * 2));
// A default member initializer has no mark: one expression.
static_assert(ops<W>{W{5}}.dm == (5 + 1) * 2);

int
main ()
{
  S s{4};
  if (waiting(s) != 5 || vof(s) != 8 || box<S>{s}.w != 5)
    __builtin_abort ();
  W w{5};
  Z z{5};
  if (twice_inc(w) != 17 || twice_inc(z) != 215 || twice_inc(5) != 20)
    __builtin_abort ();
}
