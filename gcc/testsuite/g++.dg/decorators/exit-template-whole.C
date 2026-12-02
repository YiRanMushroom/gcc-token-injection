// X2 decorators round 3 exit — a decorator before the template-head transforms the template itself (minimal form): it runs once at the definition on the prototype template; declaration_tokens_of gives the whole template declaration with its template-head; the result replaces the declaration. A void decorator before the template-head runs once on the real template.
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <cstdio>
#include <cstring>

using seq = std::meta::token_sequence;
using std::meta::punctuator;

// Re-emits the class template and appends a member function template
// before its closing brace.
consteval seq with_apply(std::meta::info tmpl) {
  seq decl = declaration_tokens_of(tmpl);
  std::size_t close = decl.size();
  while (close-- > 0)
    if (token_kind_of(decl[close]) == std::meta::token_kind::punctuator
	and punctuator_of(decl[close]) == punctuator::right_brace)
      break;
  return ^^{
    \(decl.subseq(0, close))
      template <class F>
      constexpr auto apply(F f) const { return f(value); }
    \(decl.subseq(close))
  };
}

template <class T>
struct Plain { T value; };

@with_apply template <class T>
struct Box {
  T value;
  constexpr T get() const { return value; }
};

static_assert(Box<int>{3}.get() == 3);
static_assert(Box<int>{3}.apply([](int v) { return v * 2; }) == 6);
static_assert(Box<double>{1.5}.apply([](double v) { return v + 1; }) == 2.5);

// The prototype is a template; it keeps its name; the declaration tokens
// start with the template-head.
consteval seq check(std::meta::info tmpl) {
  if (not is_template(tmpl) or identifier_of(tmpl) != "Pair") throw "not the template";
  seq decl = declaration_tokens_of(tmpl);
  if (token_kind_of(decl[0]) != std::meta::token_kind::keyword) throw "no template-head";
  return decl;
}
@check template <class A, class B> struct Pair { A a; B b; };
static_assert(sizeof(Pair<char, int>) == 2 * sizeof(int));

// Function, variable and alias templates.
consteval seq same(std::meta::info t) { return declaration_tokens_of(t); }
@same template <class T> constexpr T twice(T x) { return x + x; }
@same template <class T> constexpr T one = T(1);
@same template <class T> using ptr = T*;
static_assert(twice(2) == 4 and one<long> == 1L);
static_assert(__is_same(ptr<int>, int*));

// At class scope: a member template.
struct Outer {
  @same template <class T> static constexpr T unit = T(1);
  @with_apply template <class T> struct Inner { T value; };
};
static_assert(Outer::unit<int> == 1);
static_assert(Outer::Inner<int>{4}.apply([](int v) { return v + 1; }) == 5);

// A void decorator before the template-head: once, on the real template.
struct entry {
  const char* name;
  entry* next;
  static inline entry* head = nullptr;
  entry(const char* n) : name(n), next(head) { head = this; }
};
consteval void registered_fin(std::meta::info tmpl) {
  std::meta::queue_injection(^^{
    inline entry \(std::meta::id("reg_", identifier_of(tmpl))){\(std::meta::str_lit(identifier_of(tmpl)))};
  });
}
consteval std::meta::decorator_result registered(std::meta::info) { return std::meta::on_finalize(^^registered_fin); }
@registered template <class T> struct Vec { T* data; };
@registered template <class T> T identity(T x) { return x; }

int main() {
  for (entry* e = entry::head; e; e = e->next)
    std::printf("registered %s\n", e->name);
  if (std::strcmp(entry::head->name, "identity") or std::strcmp(entry::head->next->name, "Vec"))
    __builtin_abort();
  Vec<int> v{nullptr};
  return identity(0) + (v.data ? 1 : 0);
}
// { dg-output "registered identity\[^\n\]*\nregistered Vec" }
