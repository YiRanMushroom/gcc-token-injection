// P4380R1 §3.10, project form (macro_expr) — a macro_expr call that depends on a template parameter: the declaration is selected, and the impl evaluated, at instantiation
// PROJECT DESIGN (milestones-r1.md M8): "when the call depends on template
// parameters, selecting the declaration and expanding are postponed to
// instantiation (relies on M6's parsing during instantiation)".  This is the
// one thing raw-token macros cannot do (m7/receiver-in-template.C): two
// instantiations of one template may expand through different impls.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>
#include <string_view>

using seq = std::meta::token_sequence;

consteval auto len_impl(seq receiver, seq args) -> seq {
  return ^^{ (\(receiver)).add(::std::string_view(\(args)).size()) };
}
consteval auto one_impl(seq receiver, seq) -> seq {
  return ^^{ (\(receiver)).add(1) };
}
struct LenLogger {
  int total = 0;
  constexpr int add(int n) { return total += n; }
  [[=std::meta::macro_expr(^^len_impl)]] decltype(auto) debug(std::string_view msg);
};
struct CountLogger {
  int total = 0;
  constexpr int add(int n) { return total += n; }
  [[=std::meta::macro_expr(^^one_impl)]] decltype(auto) debug(std::string_view msg);
};

// The object is type-dependent.
template <class T>
constexpr int use(T t) {
  t.debug!("hi");
  t.debug!("hello");
  return t.total;
}
static_assert(use(LenLogger{}) == 7);           // 2 + 5
static_assert(use(CountLogger{}) == 2);         // 1 + 1

constexpr auto lam = [](auto&& l) { return l.debug!("abcd"); };
static_assert(lam(LenLogger{}) == 4);
static_assert(lam(CountLogger{}) == 1);

// An argument is type-dependent: free declarations, overloads, ADL.
consteval auto i_impl(seq, seq args) -> seq { return ^^{ (static_cast<void>(\(args)), 'i') }; }
consteval auto d_impl(seq, seq args) -> seq { return ^^{ (static_cast<void>(\(args)), 'd') }; }
[[=std::meta::macro_expr(^^i_impl)]] decltype(auto) tag(int);
[[=std::meta::macro_expr(^^d_impl)]] decltype(auto) tag(double);
template <class T>
constexpr char tag_of(T v) { return tag!(v); }
static_assert(tag_of(1) == 'i');
static_assert(tag_of(1.0) == 'd');

// The impl still receives the tokens as written in the template (`v`, `t`),
// not anything substituted; its result is parsed in the instantiation.
consteval auto ntok_impl(seq, seq args) -> seq { return ^^{ \(args.size()) }; }
template <class T> [[=std::meta::macro_expr(^^ntok_impl)]] decltype(auto) ntok(T&&);
template <class T>
constexpr int tokens(T v) { return ntok!(v); }
static_assert(tokens(0) == 1 and tokens(LenLogger{}) == 1);

// Name lookup for the expansion of a dependent call happens where the
// compiler instantiates (NOT two-phase: the tokens are parsed during the
// instantiation, see KNOWN_ISSUES.md).  A non-dependent call is expanded at
// the definition.
constexpr int helper(long) { return 1; }
consteval auto call_impl(seq, seq args) -> seq { return ^^{ helper(\(args)) }; }
template <class T> [[=std::meta::macro_expr(^^call_impl)]] decltype(auto) call(T);
template <class T>
constexpr int uses_helper(T v) { return call!(v) + call!(0); }
constexpr int helper(int) { return 2; }         // declared after the template
static_assert(uses_helper(0L) == 2);            // `call!(v)`: helper(v), v a long; `call!(0)`: expanded at the definition, helper(long)

// Not dependent: selected and expanded at the definition, even inside a
// template; errors need no instantiation.
template <class T>
int never_instantiated() {
  LenLogger l;
  return l.no_such!("x");
}

// At instantiation the selected member is not annotated: an error, because
// the template was parsed as a macro_expr call (its arguments are
// expressions, and it cannot become a raw-token invocation afterwards).
struct Plain { int total = 0; void debug(std::string_view) {} };
template <class T>
constexpr int use2(T t) { t.debug!("hi"); return t.total; }
constexpr int plain = use2(Plain{});

// `t.name!(...)` with a type-dependent `t`: macro_expr call or M7 receiver macro?
// M7 says a receiver macro is found by ordinary lookup and expanded at the
// template definition even for a dependent receiver; M8 says a dependent
// macro_expr call waits for instantiation.  At the definition the compiler
// cannot know whether T has an annotated member `name`.  Decided: if
// ordinary unqualified lookup finds a raw-token macro `name`, it is an M7
// invocation, expanded now; otherwise it is kept as a dependent macro_expr
// call.  So a visible raw-token macro hides members of the same name:
consteval auto debug2(seq receiver, seq) -> seq { return ^^{ ((\(receiver)).total + 1000) }; }
struct HasDebug2 {
  int total = 0;
  [[=std::meta::macro_expr(^^one_impl)]] decltype(auto) debug2();
};
template <class T>
constexpr int which(T t) { return t.debug2!(); }
static_assert(which(HasDebug2{}) == 1000);      // the raw-token macro, not the member

// Template parameter names in the tokens are bound at instantiation.
template <class T, int N> constexpr char a1() { return tag!(T{} + N); }
static_assert(a1<int, 1>() == 'i' && a1<double, 2>() == 'd');

// Class template: default member initializer, member function, member
// template.
template <class T> struct C {
  T v{};
  char k = tag!(v);
  constexpr char m() const { return tag!(v); }
  template <class U> constexpr char n(U u) const { return tag!(u + v); }
};
static_assert(C<int>{}.k == 'i' && C<double>{}.m() == 'd');
static_assert(C<int>{}.n(1.0) == 'd' && C<int>{}.n(1) == 'i');

// Generic lambda with implicit captures named in the arguments.
template <class T> constexpr char a2(T t) {
  int local = 0;
  auto l = [&](auto x) { return tag!(x + t + local); };
  return l(0);
}
static_assert(a2(1) == 'i' && a2(1.5) == 'd');

// A non-dependent call inside a template is selected and expanded at the
// definition.
template <class T> constexpr char a3() { return tag!(1); }
static_assert(a3<void>() == 'i');

// Statement position; the result used.
consteval auto get_impl(seq receiver, seq) -> seq { return ^^{ (\(receiver)).v }; }
struct H { int v; [[=std::meta::macro_expr(^^get_impl)]] decltype(auto) get() const; };
template <class T> constexpr int a5(T t) { t.get!(); return t.get!() + 1; }
static_assert(a5(H{4}) == 5);

// Not working: a function parameter pack named in the tokens is not visible
// when they are parsed at instantiation.
template <class... Ts> constexpr int cnt_helper(Ts...) { return sizeof...(Ts); }
consteval auto cnt_impl(seq, seq args) -> seq { return ^^{ ::cnt_helper(\(args)) }; }
template <class... Ts> [[=std::meta::macro_expr(^^cnt_impl)]] decltype(auto) cnt(Ts...);
static_assert(cnt!(1, 2, 3) == 3);
template <class... Ts> constexpr int a4(Ts... ts) { return cnt!(ts...); }
constexpr int packed = a4(1, 2, 3);

// { dg-error "macro 'no_such' has not been declared" "" { target *-*-* } 81 }
// { dg-error "'debug!' selects 'void Plain::debug.std::string_view.', which is not a" "" { target *-*-* } 89 }
// { dg-error "'constexpr int use2.T. .with T = Plain.' called in a constant expressi" "" { target *-*-* } 90 }
// { dg-message "in expansion of macro 'cnt'" "" { target *-*-* } 149 }
// { dg-error "'ts' was not declared in this scope; did you mean 'tm'." "" { target *-*-* } 149 }
