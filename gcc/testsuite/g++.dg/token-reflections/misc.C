// project extension X1 — friends, nested and local classes, member templates, a function asking for its own body
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-reflections" }

#include <meta>

consteval std::meta::info parm(std::meta::info fn, int i) { return parameters_of(fn)[i]; }
consteval bool throws(std::meta::info r) {
  try { (void)function_body_of(r); return false; }
  catch (const std::meta::exception&) { return true; }
}

namespace N {
  struct Outer {
    int v = 1;
    friend int befriended(Outer o, int k) { return o.v + k; }
    struct Inner {
      int w{4};
      Inner() : w(5) { ++w; }
      int get(int d = 6) const { return w + d; }
    };
    template <class U> Outer(U u) : v(static_cast<int>(u)) { v -= 1; }
    template <class U> static U stat(U u = U{7}) { return u; }
  };
  int befriended(Outer o, int k = 2 * 3);
}

static_assert(function_body_of(^^N::befriended) == ^^{ return o.v + k; });
static_assert(default_argument_of(parm(^^N::befriended, 1)) == ^^{ 2 * 3 });
static_assert(default_initializer_of(^^N::Outer::Inner::w) == ^^{ {4} });
static_assert(function_body_of(^^N::Outer::Inner::get) == ^^{ return w + d; });
static_assert(default_argument_of(parm(^^N::Outer::Inner::get, 0)) == ^^{ 6 });
static_assert(function_body_of(^^N::Outer::stat<int>) == ^^{ return u; });
static_assert(default_argument_of(parm(^^N::Outer::stat<int>, 0)) == ^^{ U{7} });

consteval std::meta::info ctor(std::meta::info cls) {
  for (auto m : members_of(cls, std::meta::access_context::unchecked()))
    if (is_constructor(m) && is_user_provided(m)) return m;
  throw "no constructor";
}
static_assert(member_initializers_of(ctor(^^N::Outer::Inner)) == ^^{ w(5) });
static_assert(function_body_of(ctor(^^N::Outer::Inner)) == ^^{ ++w; });

consteval std::meta::info ctor_template(std::meta::info cls) {
  for (auto m : members_of(cls, std::meta::access_context::unchecked()))
    if (is_constructor_template(m)) return m;
  throw "no constructor template";
}
static_assert(member_initializers_of(ctor_template(^^N::Outer)) == ^^{ v(static_cast<int>(u)) });
static_assert(function_body_of(ctor_template(^^N::Outer)) == ^^{ v -= 1; });

// A local class and a lambda inside a function.
consteval bool local() {
  struct L {
    int m = 8;
    int f(int a = 9) { return a + m; }
  };
  auto lam = [](int x) { return x * 2; };
  return function_body_of(^^L::f) == ^^{ return a + m; }
	 && default_argument_of(parameters_of(^^L::f)[0]) == ^^{ 9 }
	 && default_initializer_of(^^L::m) == ^^{ 8 }
	 && function_body_of(^^decltype(lam)::operator()) == ^^{ return x * 2; };
}
static_assert(local());

// DECIDED: a function's body is recorded when its closing brace has been
// parsed; inside the body it is not available yet.
void self() { static_assert(throws(^^self)); }
static_assert(!throws(^^self));

// Operators and conversion functions defined out of class.
struct Ops {
  int v;
  int operator()(int a, int b = -1) const;
  explicit operator bool() const;
};
int Ops::operator()(int a, int b) const { return a + b + v; }
Ops::operator bool() const { return v != 0; }
static_assert(function_body_of(^^Ops::operator()) == ^^{ return a + b + v; });
static_assert(default_argument_of(parm(^^Ops::operator(), 1)) == ^^{ -1 });
static_assert(function_body_of(^^Ops::operator bool) == ^^{ return v != 0; });
