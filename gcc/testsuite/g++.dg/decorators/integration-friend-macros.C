// Integration (decorators-3 with the mainline design round 2026-12-02 e): the transformed form of a decorated member function template is parsed in its reopened, complete class and uses that class's friend macros (a raw-token macro at namespace scope befriended by the class, and a hidden-friend expression macro declared `= default`), also in a class template
// { dg-do run }
// { dg-skip-if "needs std::meta::set_body (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass -fproc-macro -ftoken-reflections" }

#include <meta>
#include <string_view>

using seq = std::meta::token_sequence;

consteval std::string_view name_of(std::meta::info f)
{
  return has_template_arguments(f) ? identifier_of(template_of(f)) : identifier_of(f);
}

namespace mac {
  consteval seq base_plus(seq r, seq a) { return ^^{ ((\(r)).base + (\(a))) }; }
}

// The transformed member: calls the class's macros through *this.
consteval seq use_macros(std::meta::info f)
{
  auto ty = type_of(parameters_of(f)[0]);
  return ^^{
    \(return_type_of(f)) \(std::meta::id(name_of(f)))(\(ty) x) const
    { return (*this).base_plus!(x) + (*this).twice!(); }
  };
}
consteval seq use_raw(std::meta::info f)
{
  auto ty = type_of(parameters_of(f)[0]);
  return ^^{
    \(return_type_of(f)) \(std::meta::id(name_of(f)))(\(ty) x) const
    { return (*this).base_plus!(x) * 2; }
  };
}

struct Calc {
  int base = 10;
  friend consteval seq mac::base_plus(seq, seq);
  static consteval seq twice_impl(seq r, seq) { return ^^{ ((\(r)).base * 2) }; }
  [[=std::meta::macro_expr(^^twice_impl)]] friend decltype(auto) twice(const Calc&) = default;

  template <class T>
  @use_macros T add(T x) const { return x; }
};

template <class U>
struct Holder {
  U base;
  friend consteval seq mac::base_plus(seq, seq);

  template <class T>
  @use_raw T add(T x) const { return x; }
};

int main()
{
  Calc c;
  if (c.add(1) != 31 || c.add(2L) != 32) __builtin_abort();
  Holder<int> h{5};
  if (h.add(1) != 12) __builtin_abort();
}
