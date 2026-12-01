// project extension X1 — for a template specialization the tokens of the template definition are returned unsubstituted
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-reflections" }

#include <meta>

template <class T>
T twice(T v = T{1}) { T r = v + v; return r; }

template <class T, int N = 3>
struct Box {
  T value = T(N);
  T other{};
  Box() : value(N), other() {}
  T get(T fallback = T()) const { return value ? value : fallback; }
  T out_of_class(T a = T{2});
  template <class U> U conv(U u = U(N)) const { return u + value; }
};
template <class T, int N>
T Box<T, N>::out_of_class(T a) { return a + value; }

consteval std::meta::info parm(std::meta::info fn, int i) { return parameters_of(fn)[i]; }

static_assert(function_body_of(^^twice<int>) == ^^{ T r = v + v; return r; });
static_assert(function_body_of(^^twice<int>) == function_body_of(^^twice<double>));
static_assert(default_argument_of(parm(^^twice<int>, 0)) == ^^{ T{1} });

static_assert(default_initializer_of(^^Box<int>::value) == ^^{ T(N) });       // not `int(3)'
static_assert(default_initializer_of(^^Box<long, 5>::other) == ^^{ {} });
static_assert(function_body_of(^^Box<int>::get) == ^^{ return value ? value : fallback; });
static_assert(default_argument_of(parm(^^Box<int>::get, 0)) == ^^{ T() });
static_assert(function_body_of(^^Box<int>::out_of_class) == ^^{ return a + value; });
static_assert(default_argument_of(parm(^^Box<int>::out_of_class, 0)) == ^^{ T{2} });
// A member template of a class template.
static_assert(function_body_of(^^Box<int>::conv<long>) == ^^{ return u + value; });
static_assert(default_argument_of(parm(^^Box<int>::conv<long>, 0)) == ^^{ U(N) });

// The `T' in the returned tokens is the plain identifier.
static_assert(token_kind_of(default_argument_of(parm(^^twice<int>, 0))[0])
	      == std::meta::token_kind::identifier);

consteval std::meta::info default_ctor(std::meta::info cls) {
  for (auto m : members_of(cls, std::meta::access_context::unchecked()))
    if (is_constructor(m) && is_user_provided(m)) return m;
  throw "no constructor";
}
static_assert(member_initializers_of(default_ctor(^^Box<int>)) == ^^{ value(N), other() });

// Querying a member does not need its definition to have been instantiated.
template <class T> struct Lazy { void f() { T::does_not_exist(); } };
static_assert(function_body_of(^^Lazy<int>::f) == ^^{ T::does_not_exist(); });

// DECIDED: the template itself can be queried too and gives the same tokens.
static_assert(function_body_of(^^twice) == function_body_of(^^twice<int>));

// Explicit specializations have their own tokens.
template <> char twice<char>(char v) { return v; }
static_assert(function_body_of(^^twice<char>) == ^^{ return v; });

// An explicit specialization that is only declared has no body.
template <> short twice<short>(short v);
consteval bool throws(std::meta::info r) {
  try { (void)function_body_of(r); return false; }
  catch (const std::meta::exception&) { return true; }
}
static_assert(throws(^^twice<short>));
