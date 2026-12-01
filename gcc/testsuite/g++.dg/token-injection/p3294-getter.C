// P3294R2 spellings kept as aliases: \id(...), \tokens(e), and \(e) with
// a reflection used inside a splice.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>
using namespace std::literals;

consteval std::meta::token_sequence make_getter (std::string_view name, std::meta::info type)
{
  return ^^{
    auto \id("get_"sv, name)() const -> [:\(type):] const& {
      return \id("m_"sv, name);
    }
  };
}

consteval std::meta::token_sequence twice (std::meta::token_sequence a)
{
  return ^^{ \tokens(a) \tokens(a) };
}

static_assert (make_getter ("x", ^^int)
	       == ^^{ auto get_x() const -> [:\(^^int):] const& { return m_x; } });
static_assert (twice (^^{ a , }) == ^^{ a , a , });
// \id(...) is \(std::meta::id (...)).
static_assert (^^{ \id("get_"sv, 1) } == ^^{ \(std::meta::id ("get_", 1)) });

consteval {
  __report_tokens (twice (make_getter ("x", ^^int))); // { dg-message "auto get_x\\(\\) const -> \\\[:\\^\\^int:\\\] const& \\{ return m_x; \\} auto get_x" }
}
