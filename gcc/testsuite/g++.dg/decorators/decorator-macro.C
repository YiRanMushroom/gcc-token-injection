// Decorator macros (user decision): a consteval function
// token_sequence m (token_sequence args, info target) after @, with or
// without !, gets the bracketed tokens unparsed and the prototype of the
// declaration; its expansion takes its place among the decorators and is
// expanded again until only metafunction decorators are left.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>
#include <string_view>

using seq = std::meta::token_sequence;
using info = std::meta::info;

consteval seq same(info p) { return declaration_tokens_of(p); }

// The value of the function NAME is set by the tokens of the macro.
consteval seq value_is(seq args, info target) {
  return ^^{ @(make(\(args))) };
}
struct Maker {
  int k;
  consteval seq operator()(info p) const {
    return ^^{ int \(std::meta::id(identifier_of(p)))() { return \(k); } };
  }
};
consteval Maker make(int k) { return Maker{k}; }

namespace ns {
  consteval seq twice(seq, info) { return ^^{ @same @same }; }
  template <int N>
  consteval seq add(seq, info target) {
    // target is the declaration as written.
    return ^^{ @(make(\(N) + \(std::meta::reflect_constant
				   ((int) identifier_of(target).size())))) };
  }
}
consteval seq nothing(seq, info) { return ^^{ }; }
consteval seq attrs(seq, info) { return ^^{ [[nodiscard]] @same }; }
consteval seq nested(seq args, info) { return ^^{ @value_is{\(args)} }; }

// A struct decorator spelled like a decorator macro call.
struct S {
  int x;
  consteval seq operator()(info p) const {
    return ^^{ int \(std::meta::id(identifier_of(p)))() { return \(x); } };
  }
};

@value_is{1} int a();
@value_is!(2) int b();
@value_is[3] int c();
@ns::twice int d() { return 4; }
@ns::add<10> int e();              // 10 + size of "e"
@nothing int f() { return 6; }
@nothing{ ignored tokens } @same int g() { return 7; }
@attrs int h() { return 8; }
@nested{9} int i();
@S{.x = 10} int j();

// Order: written after expansion v1, v2, r2, r1.  Replacing decorators
// apply bottom-up (r1, then r2: each wraps the previous body, value
// 10 * previous + k, so 0 -> 1 -> 12), void ones after them, also
// bottom-up as today (v2, then v1: v1 checks that v2 ran).  No warning
// for the void decorator that a macro put below a replacing one.
consteval seq r1(info p) {
  return ^^{ constexpr int \(std::meta::id(identifier_of(p)))() {
    return 10 * []() \(body_tokens_of(function_body_of(p))) () + 1; } };
}
consteval seq r2(info p) {
  return ^^{ constexpr int \(std::meta::id(identifier_of(p)))() {
    return 10 * []() \(body_tokens_of(function_body_of(p))) () + 2; } };
}
consteval void v2_fin(info) { std::meta::queue_injection(^^{ constexpr int v2_ran = 2; }); }
consteval std::meta::decorator_result v2(std::meta::info) { return std::meta::on_finalize(^^v2_fin); }
consteval void v1_fin(info) {
  std::meta::queue_injection(^^{ static_assert(v2_ran == 2); constexpr int v1_ran = 1; });
}
consteval std::meta::decorator_result v1(std::meta::info) { return std::meta::on_finalize(^^v1_fin); }
consteval void v3_fin(info) { }
consteval std::meta::decorator_result v3(std::meta::info) { return std::meta::on_finalize(^^v3_fin); }
consteval seq order_m(seq, info) { return ^^{ @v2 @r2 }; }
consteval seq late_void(seq, info) { return ^^{ @v3 }; }
@v1 @order_m{} @r1 constexpr int ordered() { return 0; }
static_assert(ordered() == 12);
static_assert(v1_ran == 1);
@r1 @late_void{} constexpr int nw() { return 4; }
static_assert(nw() == 41);

int main() {
  if (a() != 1 || b() != 2 || c() != 3 || d() != 4 || e() != 11
      || f() != 6 || g() != 7 || h() != 8 || i() != 9 || j() != 10
      || ordered() != 12)
    __builtin_abort ();
}
