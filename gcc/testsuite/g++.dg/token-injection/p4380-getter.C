// P4380R1: the getter example with the single interpolator \(e) and
// std::meta::id, built by a consteval function from its parameters.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>
using namespace std::meta;

consteval token_sequence make_getter (std::string_view name, info type)
{
  return ^^{
    auto \(id("get_", name))() const -> \(type) const& {
      return \(id("m_", name));
    }
  };
}

// \(type) is one token standing for the type, not the keyword int.
static_assert (make_getter ("x", ^^int)
	       == ^^{ auto get_x() const -> \(^^int) const& { return m_x; } });
static_assert (make_getter ("x", ^^int)
	       != ^^{ auto get_x() const -> int const& { return m_x; } });
static_assert (make_getter ("x", ^^int) != make_getter ("y", ^^int));
static_assert (make_getter ("x", ^^int) != make_getter ("x", ^^long));

consteval token_sequence both (token_sequence a, token_sequence b, int n)
{
  // A token sequence is inserted in place; an integer is one token.
  return ^^{ \(a) \(b) int \(id("n", n)) = \(std::meta::reflect_constant(n * 2)); };
}
static_assert (both (make_getter ("x", ^^int), ^^{ ; }, 3)
	       == ^^{ auto get_x() const -> \(^^int) const& { return m_x; } ;
		      int n3 = \(std::meta::reflect_constant(6)); });

consteval {
  __report_tokens (make_getter ("x", ^^int)); // { dg-message "token sequence: auto get_x\\(\\) const -> \\^\\^int const& \\{ return m_x; \\}" }
  __report_tokens (both (^^{ a }, ^^{ b }, 4)); // { dg-message "token sequence: a b int n4 = std::meta::reflect_constant\\(8\\);" }
}
