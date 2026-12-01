// project extension (milestones-r1.md X2) — class(metafn) Name { }: the written body is parsed as a hidden prototype class, metafn(^^prototype) returns tokens, and those tokens are parsed as the body of the real class Name
// The metafunction decides everything that is in Name: a member of the
// prototype that it does not write out again is not there.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <type_traits>

// Ignores the prototype.
consteval auto fixed(std::meta::info) -> std::meta::token_sequence {
  return ^^{
    int x = 1;
    int y = 2;
    constexpr int sum() const { return x + y; }
    static constexpr int dims = 2;
  };
}

// Writes the prototype's data members out again and adds a member function.
consteval auto with_count(std::meta::info proto) -> std::meta::token_sequence {
  std::meta::token_sequence body = ^^{ };
  int n = 0;
  for (auto m : nonstatic_data_members_of(proto, std::meta::access_context::unchecked())) {
    body += ^^{ \(type_of(m)) \(std::meta::id(identifier_of(m))) {}; };
    ++n;
  }
  body += ^^{ static constexpr int member_count() { return \(n); } };
  return body;
}

// An empty result: an empty class.
consteval auto drop(std::meta::info) -> std::meta::token_sequence { return ^^{ }; }

struct(fixed) Point { };
struct(with_count) Pair {
  int first;
  double second;
  void not_copied() {}
};
struct(drop) Nothing { int ignored; };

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
static_assert(members_of(^^Pair, std::meta::access_context::unchecked()).size() >= 3);
template <class T> concept has_not_copied = requires (T t) { t.not_copied(); };
static_assert(not has_not_copied<Pair>);
static_assert(std::is_empty_v<Nothing>);

// The class-key of the head is the class-key of Name: default access of the
// returned body follows it.
// Decided: access in the returned body starts at the default of the class-key;
// the prototype access specifiers are not carried over. The metafunction
// writes `public:` itself, or asks
// is_public(m) and so on.
consteval auto counter(std::meta::info) -> std::meta::token_sequence {
  return ^^{
    int n = 0;
  public:
    void bump() { ++n; }
    int value() const { return n; }
  };
}
class(counter) Counter { };
static_assert(not std::is_aggregate_v<Counter>);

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
