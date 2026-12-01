// project extension X1 — member_initializers_of(ctor): the mem-initializer-list after `:', without the `:' and the body; empty when there is none
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-reflections" }

#include <cstddef>
#include <meta>
#include <string_view>

struct Base { constexpr Base(int) {} };
template <class T> struct TBase { constexpr TBase(T) {} };

struct S : Base, TBase<int> {
  int a, b;
  constexpr S() : Base(0), TBase<int>(0), a(1), b{2} {}
  constexpr S(int v) : S() { a = v; }                 // delegating
  constexpr S(int x, int y) : Base{x}, TBase<int>{y}, a(x + y), b((x, y)) { int unused = 0; (void)unused; }
  constexpr S(char) : Base(1), TBase<int>(1), a(later), b(0) { a = b = 0; }
  constexpr S(long) noexcept(true) : Base(2), TBase(2), a(), b() {}
  S(double);                                          // defined out of class below
  constexpr S(float, int = 3) try : Base(3), TBase<int>(3), a(4), b(5) {} catch (...) {}
  static constexpr int later = 3;
};
S::S(double d) : Base(9), TBase<int>(9), a(static_cast<int>(d)), b(0) {}

template <class... Bs>
struct Many : Bs... {
  constexpr Many() : Bs()... {}
};

consteval std::meta::info ctor(std::meta::info cls, std::meta::info first_param_type, std::size_t arity) {
  for (auto m : members_of(cls, std::meta::access_context::unchecked())) {
    if (!is_constructor(m) || !is_user_provided(m)) continue;
    auto ps = parameters_of(m);
    if (ps.size() != arity) continue;
    if (arity == 0 || type_of(ps[0]) == first_param_type) return m;
  }
  throw "no such constructor";
}

static_assert(member_initializers_of(ctor(^^S, ^^void, 0)) == ^^{ Base(0), TBase<int>(0), a(1), b{2} });
static_assert(member_initializers_of(ctor(^^S, ^^int, 1)) == ^^{ S() });
static_assert(member_initializers_of(ctor(^^S, ^^int, 2)) == ^^{ Base{x}, TBase<int>{y}, a(x + y), b((x, y)) });
static_assert(member_initializers_of(ctor(^^S, ^^char, 1)) == ^^{ Base(1), TBase<int>(1), a(later), b(0) });
static_assert(member_initializers_of(ctor(^^S, ^^long, 1)) == ^^{ Base(2), TBase(2), a(), b() });
static_assert(member_initializers_of(ctor(^^S, ^^double, 1))
	      == ^^{ Base(9), TBase<int>(9), a(static_cast<int>(d)), b(0) });
// function-try-block: still just the list
static_assert(member_initializers_of(ctor(^^S, ^^float, 2)) == ^^{ Base(3), TBase<int>(3), a(4), b(5) });
static_assert(std::string_view(stringize(member_initializers_of(ctor(^^S, ^^void, 0))))
	      == "Base(0), TBase<int>(0), a(1), b{2}");

// No mem-initializer-list: empty, no exception.
struct Plain {
  int v;
  constexpr Plain() { v = 1; }
  constexpr Plain(int) try { v = 2; } catch (...) {}
};
static_assert(member_initializers_of(ctor(^^Plain, ^^void, 0)).empty());
static_assert(member_initializers_of(ctor(^^Plain, ^^int, 1)) == ^^{ });

// Pack expansion in the pattern is returned as written.
struct B1 {}; struct B2 {};
static_assert(member_initializers_of(ctor(^^Many<B1, B2>, ^^void, 0)) == ^^{ Bs()... });
