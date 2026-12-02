// Shared by mangle.C and mangle-tu2.cc: prototypes and real classes that
// both emit symbols (inline member functions and static data members that
// are odr-used), in a chain and in two specializations.

#include <meta>

using seq = std::meta::token_sequence;

// The real class gets the prototype's static member functions and static
// data members again; each one uses the prototype's, so both are emitted.
consteval seq forward(std::meta::info proto) {
  auto ctx = std::meta::access_context::unchecked();
  seq body = ^^{ public: };
  for (auto m : members_of(proto, ctx)) {
    if (is_function(m) and is_static_member(m) and has_identifier(m))
      body += ^^{ static int \(std::meta::id(identifier_of(m)))() { return \(m)() + 100; } };
    else if (is_variable(m) and is_static_member(m))
      body += ^^{
	static inline int \(std::meta::id(identifier_of(m))) = \(m) + 1;
	static int* \(std::meta::id(identifier_of(m), "_proto"))() { return &\(m); }
      };
  }
  return ^^{ struct \(std::meta::id(identifier_of(proto))) { \(body) }; };
}

namespace geo {
  @forward struct Point {
    static int f() { return 1; }
    static inline int count = 7;
  };
}
// Two prototypes and the real class, all named Chained.
@forward @forward struct Chained {
  static int f() { return 2; }
};
// One prototype per specialization, all named Box.
template <class T>
@forward struct Box {
  static int f() { return sizeof(T); }
};
// A nested class: the prototype is in a hidden nested class of Outer.
struct Outer {
  @forward struct Inner {
    static int f() { return 3; }
  };
};

inline int sum() {
  return geo::Point::f() + geo::Point::count + *geo::Point::count_proto()
	 + Chained::f() + Box<int>::f() + Box<long>::f() + Outer::Inner::f();
}

int tu2();
