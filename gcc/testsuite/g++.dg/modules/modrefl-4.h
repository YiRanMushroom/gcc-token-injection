// A library header that modrefl-4_a.C wraps in a named module.
namespace lib {
  inline int add(int a, int b) { return a + b; }
  inline double add(double a, double b) { return a + b + 0.5; }
  struct Point { int x, y; };
  template<class T> struct Box { T v; T get() const { return v; } };
  template<class T> constexpr T zero = T(3);
  enum Color { red, green, blue };
  enum class Mode { on, off };
  using Int = long;
  namespace detail {
    inline int helper() { return 42; }
    namespace deeper { inline int deep() { return 43; } }
  }
  namespace dalias = detail;
  template<class T> concept Small = sizeof(T) <= 4;
  template<class T> T twice(T x) { return x + x; }
  inline int counter = 10;
  inline int not_wrapped() { return 0; }
  inline int from_class_body() { return 44; }
  inline int from_function_body() { return 45; }
}
