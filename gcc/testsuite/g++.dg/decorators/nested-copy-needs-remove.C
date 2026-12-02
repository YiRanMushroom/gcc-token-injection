// X2 decorators — a decorated class nested in a decorated class whose decorator copies the body: the inner definition is parsed again from the copied tokens in every outer stage, and the inner decorator runs again each time on a new prototype whose X1 reflections work (combination test t06, ported from class(metafn))
// { dg-do run }
// { dg-skip-if "needs std::meta::remove (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass -ftoken-reflections" }

#include <meta>

using seq = std::meta::token_sequence;
using std::meta::info;

// Copies the body (X1) and adds a marker.
consteval seq copy(info proto) {
  return ^^{
    struct \(std::meta::id(identifier_of(proto))) {
    public:
      \(member_specification_tokens_of(class_definition_of(proto)))
      static constexpr bool copied = true;
    };
  };
}

@copy struct Outer {
  @copy struct Inner { int a = 1; };
  Inner in;
  int b = 2;
};
static_assert(Outer::copied && Outer::Inner::copied && Outer{}.in.a == 1);

// The same with declaration_tokens_of and two outer stages: the inner
// decorator runs three times (the written outer prototype, the second outer
// prototype, the real Outer2), each time on a class defined in tokens that
// came from a copy (except the first), and its X1 queries work every time.
consteval seq same(info proto) { return declaration_tokens_of(proto); }

struct Base { };
consteval seq inspect_class(info proto) {
  auto def = class_definition_of(proto);
  if (class_key_of(def) != std::meta::class_key::struct_) throw "class key";
  if (base_clause_tokens_of(def).size() != 2) throw "base clause";        // public Base
  if (member_specification_tokens_of(def).size() == 0) throw "body";
  return declaration_tokens_of(proto);
}

@same @same struct Outer2 {
  @inspect_class struct Deep : public Base { constexpr int f(int x = 4) { return x - 1; } };
  Deep d;
};
static_assert(Outer2{}.d.f() == 3);

// Function bodies and default arguments of a class defined in copied
// tokens (the second prototype here is parsed from same's result).
consteval seq inspect_functions(info proto) {
  for (auto m : members_of(proto, std::meta::access_context::unchecked()))
    if (is_function(m) and has_identifier(m) and identifier_of(m) == "f") {
      if (body_tokens_of(function_body_of(m)).size() != 7) throw "function body";  // { return x - 1; }
      if (default_argument_of(parameters_of(m)[0]).size() != 1) throw "default argument";
    }
  return inspect_class(proto);
}
@inspect_functions @same struct Top : public Base { constexpr int f(int x = 4) { return x - 1; } };
static_assert(Top{}.f() == 3);

// A queued injection is parsed from tokens too.
consteval {
  std::meta::queue_injection(^^{ struct Injected { int g() { return 1; } }; });
}
static_assert(member_specification_tokens_of(class_definition_of(^^Injected)).size() == 9);

int main() {
  Outer o;
  if (o.in.a + o.b != 3) __builtin_abort();
}
