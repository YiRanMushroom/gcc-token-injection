// project extension X1 — exit example, without injection: a "mixin" that puts the members of two classes into the text of a third
// { dg-do compile }
// { dg-options "-std=c++26 -ftoken-reflections" }

#include <meta>
#include <string_view>

struct Counter {
  int count = 0;
  void bump() { ++count; }
};
struct Named {
  const char* name = "none";
  const char* who() const { return name; }
};

consteval std::meta::token_sequence combine(std::string_view name, std::meta::info a, std::meta::info b) {
  return ^^{
    struct \(std::meta::id(name)) {
      \(member_specification_tokens_of(class_definition_of(a)))
      \(member_specification_tokens_of(class_definition_of(b)))
    };
  };
}

static_assert(combine("Combined", ^^Counter, ^^Named)
	      == ^^{ struct Combined {
		       int count = 0;
		       void bump() { ++count; }
		       const char* name = "none";
		       const char* who() const { return name; }
		     }; });

consteval { std::constexpr_print_str(display_string_of(combine("Combined", ^^Counter, ^^Named))); }
// { dg-message "constexpr message: struct Combined . int count = 0; void bump.. . ..count; . const char ?\\* ?name = \"none\"; const char ?\\* ?who.. const . return name; . .;" "" { target *-*-* } .-1 }
