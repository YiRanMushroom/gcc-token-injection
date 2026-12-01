// project extension X1 — declaration_tokens_of(f): the declaration of a function as written, without the body
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-reflections" }

#include <meta>
#include <string_view>
#include <type_traits>
#include <utility>

consteval bool throws(std::meta::info r) {
  try { (void)declaration_tokens_of(r); return false; }
  catch (const std::meta::exception&) { return true; }
}

// Plain function; the head and the body together reproduce it.
int plain(int x, int y = 10) { return x + y; }
static_assert(declaration_tokens_of(^^plain) == ^^{ int plain(int x, int y = 10) });
static_assert(std::is_same_v<decltype(declaration_tokens_of(^^plain)), std::meta::token_sequence>);
static_assert(^^{ \(declaration_tokens_of(^^plain)) { \(function_body_of(^^plain)) } }
	      == ^^{ int plain(int x, int y = 10) { return x + y; } });

// Leading attributes, decl-specifiers, noexcept, trailing return type.
[[nodiscard]] static inline constexpr auto trail(int x) noexcept -> int { return x; }
static_assert(declaration_tokens_of(^^trail)
	      == ^^{ [[nodiscard]] static inline constexpr auto trail(int x) noexcept -> int });

// Several declarations: the first one until there is a definition, then
// the head of the definition.  Default arguments stay where they were written.
void redecl(int a = 1, int b = 2);
void redecl(int a, int b);
static_assert(declaration_tokens_of(^^redecl) == ^^{ void redecl(int a = 1, int b = 2) });
void redecl(int a, int b) {}
static_assert(declaration_tokens_of(^^redecl) == ^^{ void redecl(int a, int b) });
void redecl(int a, int b);
static_assert(declaration_tokens_of(^^redecl) == ^^{ void redecl(int a, int b) });

// Stops before `= delete', `= default', `= 0' and `;'.
void deleted(int) = delete;
static_assert(declaration_tokens_of(^^deleted) == ^^{ void deleted(int) });

struct Base {
  virtual int v(int) const noexcept;
  virtual void pv() = 0;
  virtual ~Base();
};
struct S : Base {
  int a, b;
  S(int x, int y = 2) : a(x), b(y) { }
  explicit S(double) try : a(0), b(0) { } catch (...) { }
  S() = default;
  int v(int k) const noexcept override final { return k; }
  void pv() override;
  static int stat(std::pair<int, int> p = std::pair<int, int>(1, 2));
  template <class U> requires (sizeof(U) > 1) U conv(U u = U()) const { return u; }
  [[nodiscard]] int attr() const;
  ~S();
  operator int() const { return a; }
};
void S::pv() { }
int S::stat(std::pair<int, int> p) { return p.first; }
S::~S() { }

consteval std::meta::info ctor(std::meta::info cls, unsigned arity, bool defaulted = false) {
  for (auto m : members_of(cls, std::meta::access_context::unchecked()))
    if (is_constructor(m) && is_user_declared(m) && parameters_of(m).size() == arity
	&& is_defaulted(m) == defaulted)
      return m;
  throw "no constructor";
}

static_assert(declaration_tokens_of(^^Base::pv) == ^^{ virtual void pv() });
// Defined in the class: the tokens written in the class.
static_assert(declaration_tokens_of(^^S::v) == ^^{ int v(int k) const noexcept override final });
static_assert(declaration_tokens_of(^^S::operator int) == ^^{ operator int() const });
// Declared in the class and not defined: the declaration in the class.
static_assert(declaration_tokens_of(^^S::attr) == ^^{ [[nodiscard]] int attr() const });
// Defined out of class: the head of the definition, with its qualifier
// and without what only the in-class declaration has.
static_assert(declaration_tokens_of(^^S::pv) == ^^{ void S::pv() });
static_assert(declaration_tokens_of(^^S::stat) == ^^{ int S::stat(std::pair<int, int> p) });
static_assert(declaration_tokens_of(^^S::~S) == ^^{ S::~S() });
// Constructors: stops before the ctor-initializer and before `try'.
static_assert(declaration_tokens_of(ctor(^^S, 2)) == ^^{ S(int x, int y = 2) });
static_assert(declaration_tokens_of(ctor(^^S, 1)) == ^^{ explicit S(double) });
static_assert(declaration_tokens_of(ctor(^^S, 0, true)) == ^^{ S() });
static_assert(^^{ \(declaration_tokens_of(ctor(^^S, 2))) : \(member_initializers_of(ctor(^^S, 2))) { \(function_body_of(ctor(^^S, 2))) } }
	      == ^^{ S(int x, int y = 2) : a(x), b(y) { } });

// Templates: the template head and requires-clauses are part of it, and a
// specialization gives the tokens of the template.
template <class T> requires true
constexpr T twice(T v) noexcept(noexcept(v + v)) requires (sizeof(T) > 0) { return v + v; }
static_assert(declaration_tokens_of(^^twice)
	      == ^^{ template <class T> requires true
		     constexpr T twice(T v) noexcept(noexcept(v + v)) requires (sizeof(T) > 0) });
static_assert(declaration_tokens_of(^^twice<int>) == declaration_tokens_of(^^twice));
template <> constexpr char twice<char>(char v) noexcept { return v; }
static_assert(declaration_tokens_of(^^twice<char>) == ^^{ template <> constexpr char twice<char>(char v) noexcept });

static_assert(declaration_tokens_of(^^S::conv<long>)
	      == ^^{ template <class U> requires (sizeof(U) > 1) U conv(U u = U()) const });

template <class T, int N = 3>
struct Box {
  T get(T fallback = T()) const { return fallback; }
  T out_of_class(T a = T{2});
};
template <class T, int N>
T Box<T, N>::out_of_class(T a) { return a; }
static_assert(declaration_tokens_of(^^Box<int>::get) == ^^{ T get(T fallback = T()) const });
static_assert(declaration_tokens_of(^^Box<int>::out_of_class)
	      == ^^{ template <class T, int N> T Box<T, N>::out_of_class(T a) });

// Lambdas, implicit functions and non-functions throw.
constexpr auto lam = [](int x) { return x; };
static_assert(throws(^^decltype(lam)::operator()));
struct Implicit { int v; };
consteval bool all_throw(std::meta::info cls) {
  for (auto m : members_of(cls, std::meta::access_context::unchecked()))
    if (is_function(m) && !throws(m)) return false;
  return true;
}
static_assert(all_throw(^^Implicit));
static_assert(throws(^^int));
static_assert(throws(^^S::a));
static_assert(throws(^^S));

consteval { std::constexpr_print_str(stringize(declaration_tokens_of(^^trail))); }
// { dg-message "constexpr message: ..nodiscard.. static inline constexpr auto trail.int x. noexcept -> int" "" { target *-*-* } .-1 }

constexpr auto t = declaration_tokens_of(^^lam);   // { dg-error "uncaught exception" }
