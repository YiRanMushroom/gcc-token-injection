// project extension X1 — member_initializers_of(body): one (what is initialized, initializer tokens) pair per mem-initializer, in source order
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-reflections" }

#include <cstddef>
#include <meta>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

struct Base { constexpr Base(int) {} };
template <class T> struct TBase { constexpr TBase(T) {} };

struct S : Base, TBase<int> {
  int a, b;
  constexpr S() : Base(0), TBase<int>(0), a(1), b{2} {}
  constexpr S(int v) : S() { a = v; }                 // delegating to S()
  constexpr S(int x, int y) : Base{x}, TBase<int>{y}, a(x + y), b((x, y)) { int unused = 0; (void)unused; }
  constexpr S(char c) : S(c, 1) { }                   // delegating to S(int, int)
  constexpr S(long) noexcept(true) : Base(2), TBase(2), a(), b() {}
  S(double);                                          // defined out of class below
  constexpr S(float, int = 3) try : b(5), a(later), TBase<int>(3), Base(3) {} catch (...) {}
  static constexpr int later = 3;
};
S::S(double d) : Base(9), TBase<int>(9), a(static_cast<int>(d)), b(0) {}

consteval std::meta::info ctor(std::meta::info cls, std::meta::info first_param_type, std::size_t arity) {
  for (auto m : members_of(cls, std::meta::access_context::unchecked())) {
    if (!is_constructor(m) || !is_user_provided(m)) continue;
    auto ps = parameters_of(m);
    if (ps.size() != arity) continue;
    if (arity == 0 || type_of(ps[0]) == first_param_type) return m;
  }
  throw "no such constructor";
}
consteval auto inits(std::meta::info c) { return member_initializers_of(function_body_of(c)); }

static_assert(std::is_same_v<decltype(member_initializers_of(function_body_of(ctor(^^S, ^^void, 0)))),
			     std::vector<std::pair<std::meta::info, std::meta::token_sequence>>>);

// Bases give the type, members the member; the tokens keep ( ) or { }.
static_assert(inits(ctor(^^S, ^^void, 0)).size() == 4);
static_assert(inits(ctor(^^S, ^^void, 0))[0].first == ^^Base);
static_assert(inits(ctor(^^S, ^^void, 0))[0].second == ^^{ (0) });
static_assert(inits(ctor(^^S, ^^void, 0))[1].first == ^^TBase<int>);
static_assert(inits(ctor(^^S, ^^void, 0))[1].second == ^^{ (0) });
static_assert(inits(ctor(^^S, ^^void, 0))[2].first == ^^S::a);
static_assert(inits(ctor(^^S, ^^void, 0))[2].second == ^^{ (1) });
static_assert(inits(ctor(^^S, ^^void, 0))[3].first == ^^S::b);
static_assert(inits(ctor(^^S, ^^void, 0))[3].second == ^^{ {2} });

// A delegating constructor: the constructor that the delegation selects.
static_assert(inits(ctor(^^S, ^^int, 1)).size() == 1);
static_assert(inits(ctor(^^S, ^^int, 1))[0].first == ctor(^^S, ^^void, 0));
static_assert(inits(ctor(^^S, ^^int, 1))[0].first != ^^S);
static_assert(is_constructor(inits(ctor(^^S, ^^int, 1))[0].first));
static_assert(inits(ctor(^^S, ^^int, 1))[0].second == ^^{ () });
static_assert(inits(ctor(^^S, ^^char, 1))[0].first == ctor(^^S, ^^int, 2));
static_assert(inits(ctor(^^S, ^^char, 1))[0].second == ^^{ (c, 1) });

static_assert(inits(ctor(^^S, ^^int, 2))[0].second == ^^{ {x} });
static_assert(inits(ctor(^^S, ^^int, 2))[1].second == ^^{ {y} });
static_assert(inits(ctor(^^S, ^^int, 2))[2].second == ^^{ (x + y) });
static_assert(inits(ctor(^^S, ^^int, 2))[3].second == ^^{ ((x, y)) });
// A base named by its injected-class-name / with deduced arguments.
static_assert(inits(ctor(^^S, ^^long, 1))[1].first == ^^TBase<int>);
static_assert(inits(ctor(^^S, ^^long, 1))[2].second == ^^{ () });
// Defined out of class.
static_assert(inits(ctor(^^S, ^^double, 1)).size() == 4);
static_assert(inits(ctor(^^S, ^^double, 1))[2].first == ^^S::a);
static_assert(inits(ctor(^^S, ^^double, 1))[2].second == ^^{ (static_cast<int>(d)) });
// function-try-block; source order, not initialization order.
static_assert(inits(ctor(^^S, ^^float, 2))[0].first == ^^S::b);
static_assert(inits(ctor(^^S, ^^float, 2))[1].first == ^^S::a);
static_assert(inits(ctor(^^S, ^^float, 2))[1].second == ^^{ (later) });
static_assert(inits(ctor(^^S, ^^float, 2))[3].first == ^^Base);

// No ctor-initializer, and non-constructors: empty.
struct Plain {
  int v;
  constexpr Plain() { v = 1; }
  constexpr Plain(int) try { v = 2; } catch (...) {}
  void f() { }
};
static_assert(inits(ctor(^^Plain, ^^void, 0)).empty());
static_assert(inits(ctor(^^Plain, ^^int, 1)).empty());
static_assert(inits(^^Plain::f).empty());

// DECIDED: a pack expansion gives the null reflection and the whole
// mem-initializer as written, `...' included.
template <class... Bs>
struct Many : Bs... {
  int m;
  constexpr Many() : Bs()..., m(1) {}
};
struct B1 {}; struct B2 {};
static_assert(inits(ctor(^^Many<B1, B2>, ^^void, 0)).size() == 2);
static_assert(inits(ctor(^^Many<B1, B2>, ^^void, 0))[0].first == std::meta::info{});
static_assert(inits(ctor(^^Many<B1, B2>, ^^void, 0))[0].second == ^^{ Bs()... });
static_assert(inits(ctor(^^Many<B1, B2>, ^^void, 0))[1].first == ^^Many<B1, B2>::m);
static_assert(inits(ctor(^^Many<B1, B2>, ^^void, 0))[1].second == ^^{ (1) });

// Templates: members are those of the class the constructor belongs to; a
// non-dependent base is its type; a dependent base gives the null
// reflection and the whole mem-initializer.
template <class T>
struct Box : Base, TBase<T> {
  T value;
  constexpr Box() : Base(1), TBase<T>(T()), value(T(2)) { }
  constexpr Box(int) : Box() { }
};
static_assert(inits(ctor(^^Box<long>, ^^void, 0)).size() == 3);
static_assert(inits(ctor(^^Box<long>, ^^void, 0))[0].first == ^^Base);
static_assert(inits(ctor(^^Box<long>, ^^void, 0))[1].first == std::meta::info{});
static_assert(inits(ctor(^^Box<long>, ^^void, 0))[1].second == ^^{ TBase<T>(T()) });
static_assert(inits(ctor(^^Box<long>, ^^void, 0))[2].first == ^^Box<long>::value);
static_assert(inits(ctor(^^Box<long>, ^^void, 0))[2].second == ^^{ (T(2)) });
// DECIDED: a delegation in a class template gives the class until the
// constructor's definition has been instantiated, the target after that.
static_assert(inits(ctor(^^Box<long>, ^^int, 1))[0].first == ^^Box<long>);
constexpr Box<short> used(1);
static_assert(inits(ctor(^^Box<short>, ^^int, 1))[0].first == ctor(^^Box<short>, ^^void, 0));
