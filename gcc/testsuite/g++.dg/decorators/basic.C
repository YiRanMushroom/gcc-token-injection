// X2 decorators — @m struct Name { }: the written class is a hidden prototype, m(^^prototype) returns tokens, and those tokens are parsed where the class was written; they may declare zero, one or several things
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

using seq = std::meta::token_sequence;

// `struct Name { BODY };` for the prototype's name.
consteval seq as_class(std::meta::info proto, seq body) {
  return ^^{ struct \(std::meta::id(identifier_of(proto))) { \(body) }; };
}

// Ignores the prototype.
consteval auto fixed(std::meta::info proto) -> seq {
  return as_class(proto, ^^{
    int x = 1;
    int y = 2;
    constexpr int sum() const { return x + y; }
    static constexpr int dims = 2;
  });
}

// Writes the prototype's data members out again and adds a member function.
consteval auto with_count(std::meta::info proto) -> seq {
  seq body = ^^{ };
  int n = 0;
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked())) {
    body += ^^{ \(type_of(m)) \(std::meta::id(identifier_of(m))) {}; };
    ++n;
  }
  body += ^^{ static constexpr int member_count() { return \(n); } };
  return as_class(proto, body);
}

// An empty class of the same name.
consteval auto empty(std::meta::info proto) -> seq { return as_class(proto, ^^{ }); }

@fixed struct Point { };
@with_count struct Pair {
  int first;
  double second;
  void not_copied() {}
};
@empty struct Nothing { int ignored; };

// Name is an ordinary class: not an alias, not a specialization of anything.
static_assert(std::is_class_v<Point> and std::is_aggregate_v<Point>);
static_assert(is_class_type(^^Point) and not is_type_alias(^^Point));
static_assert(identifier_of(^^Point) == "Point");
static_assert(sizeof(Point) == 2 * sizeof(int) and Point::dims == 2);
constexpr Point p{3, 4};
static_assert(p.sum() == 7);

static_assert(std::is_same_v<decltype(Pair::first), int>);
static_assert(std::is_same_v<decltype(Pair::second), double>);
static_assert(Pair::member_count() == 2);
template <class T> concept has_not_copied = requires (T t) { t.not_copied(); };
static_assert(not has_not_copied<Pair>);
static_assert(std::is_empty_v<Nothing>);

// The decorator writes the class-key: class gives private by default.
consteval auto counter(std::meta::info proto) -> seq {
  return ^^{
    class \(std::meta::id(identifier_of(proto))) {
      int n = 0;
    public:
      void bump() { ++n; }
      int value() const { return n; }
    };
  };
}
@counter class Counter { };
static_assert(not std::is_aggregate_v<Counter>);

// Zero declarations: the name is not declared at all.
consteval auto erase(std::meta::info) -> seq { return ^^{ }; }
@erase struct Gone { };

// Several declarations.
consteval auto with_factory(std::meta::info proto) -> seq {
  auto name = std::meta::id(identifier_of(proto));
  return ^^{
    \(as_class(proto, ^^{ int v = 7; }))
    constexpr \(name) \(std::meta::id("make_", identifier_of(proto)))() { return {}; }
  };
}
@with_factory struct Widget { };
static_assert(make_Widget().v == 7);

// Usable like any class afterwards.
struct Derived : Point { int z = 3; };
Point global_point;
Point make() { return {5, 6}; }
struct Point;                           // redeclaration of the same class: fine

int main() {
  Counter c;
  c.bump();
  c.bump();
  if (c.value() != 2) __builtin_abort();
  if (make().sum() != 11 or global_point.sum() != 3 or Derived{}.z != 3) __builtin_abort();
}
