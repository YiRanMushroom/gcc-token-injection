// X2 — class templates: the metafunction expressions are substituted per instantiation, chains, bases, member templates, X1 on the prototype of a specialization
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>
#include <type_traits>

using seq = std::meta::token_sequence;

consteval auto copy_data(std::meta::info proto) -> seq {
  seq body = ^^{ };
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked()))
    body += ^^{ \(type_of(m)) \(std::meta::id(identifier_of(m))) {}; };
  return body;
}

// A metafunction that depends on the template argument.
template <class Extra>
struct add_member_fn {
  consteval seq operator()(std::meta::info proto) const {
    return ^^{ \(copy_data(proto)) \(^^Extra) extra {}; };
  }
};
template <class Extra>
constexpr add_member_fn<Extra> add_member{};

template <class T>
struct(add_member<T>) Holder {
  int id;
};
static_assert(std::is_same_v<decltype(Holder<double>::extra), double>);
static_assert(std::is_same_v<decltype(Holder<char>::extra), char>);
static_assert(std::is_same_v<decltype(Holder<char>::id), int>);

// A chain in a template; the second stage copies the first one's tokens.
consteval auto pass_on(std::meta::info proto) -> seq {
  return member_specification_tokens_of(class_definition_of(proto));
}
template <class T>
struct(add_member<T>, pass_on) Chained {
  T v;
};
static_assert(std::is_same_v<decltype(Chained<long>::v), long>);
static_assert(std::is_same_v<decltype(Chained<long>::extra), long>);

// The written body of a specialization's prototype, as tokens.
consteval auto body_size(std::meta::info proto) -> seq {
  auto n = member_specification_tokens_of(class_definition_of(proto)).size();
  return ^^{ static constexpr unsigned tokens = \(n); };
}
template <class T>
struct(body_size) Measured { T a; T b; };
static_assert(Measured<int>::tokens == 6);

// A base-clause that depends on the template parameter: on the
// specialization and on its prototype.
template <class T> struct Base { T b = 3; };
consteval auto getter(std::meta::info proto) -> seq {
  if (bases_of(proto, std::meta::access_context::unchecked()).size() != 1)
    throw "prototype without its base";
  return ^^{ constexpr auto get() const { return this->b; } };
}
template <class T>
struct(getter) Derived : Base<T> { };
static_assert(std::is_base_of_v<Base<short>, Derived<short>>);
static_assert(Derived<int>{}.get() == 3);

// A member template of a non-template class.
struct Outer {
  template <class T>
  struct(copy_data) Inner { T x; };
};
static_assert(std::is_same_v<decltype(Outer::Inner<bool>::x), bool>);

int main() {
  Holder<int> h;
  h.extra = 4;
  Chained<int> c;
  c.v = 1;
  if (h.extra + c.v != 5 or Derived<long>{}.get() != 3) __builtin_abort();
}
