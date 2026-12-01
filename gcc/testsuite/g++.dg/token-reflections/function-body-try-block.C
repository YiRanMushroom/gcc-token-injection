// project extension X1 — function-try-block: function_body_of returns `try' through the last handler, without the mem-initializer-list
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-reflections" }

#include <meta>

int f(int x) try { return x; } catch (int) { return 1; } catch (...) { return 2; }

static_assert(function_body_of(^^f)
	      == ^^{ try { return x; } catch (int) { return 1; } catch (...) { return 2; } });

struct S {
  int a, b;
  S(int v) try : a(v), b{v} { a += 1; } catch (...) { throw; }
  S() try { a = b = 0; } catch (...) { }
  void m() try { a = 1; } catch (...) { }
};

consteval std::meta::info ctor(std::meta::info cls, unsigned arity) {
  for (auto m : members_of(cls, std::meta::access_context::unchecked()))
    if (is_constructor(m) && is_user_provided(m) && parameters_of(m).size() == arity) return m;
  throw "no constructor";
}

// DECIDED: the ctor-initializer is cut out, so that { \(body) } is always a
// valid function body; the list is available separately.
static_assert(function_body_of(ctor(^^S, 1)) == ^^{ try { a += 1; } catch (...) { throw; } });
static_assert(member_initializers_of(ctor(^^S, 1)) == ^^{ a(v), b{v} });
static_assert(function_body_of(ctor(^^S, 0)) == ^^{ try { a = b = 0; } catch (...) { } });
static_assert(member_initializers_of(ctor(^^S, 0)).empty());
static_assert(function_body_of(^^S::m) == ^^{ try { a = 1; } catch (...) { } });
