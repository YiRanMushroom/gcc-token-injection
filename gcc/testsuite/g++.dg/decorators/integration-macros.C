// Integration (X2 with the mainline round 2026-12-02 b): spliced macro calls in a @metafn class body and in the tokens the metafunction returns; dependent macro calls in member templates (rest-of-block deferral) in the prototype and in the real class, non-template and class template; a macro declared after the class is rejected in a deferred region of the real class
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass -fproc-macro -ftoken-reflections" }

#include <meta>

using seq = std::meta::token_sequence;

// Decorators return declarations: the class definition with the
// prototype's name around BODY.
consteval std::meta::token_sequence as_class(std::meta::info p, std::meta::token_sequence body) {
  return ^^{ struct \(std::meta::id(identifier_of(p))) { \(body) }; };
}

consteval auto int_ty(seq, seq) -> seq { return ^^{ int }; }
consteval auto dbl(seq, seq a) -> seq { return ^^{ ((\(a)) * 2) }; }
// A raw-token macro with the name of an ordinary member function: `!`
// matches macros only.
consteval auto size(seq r, seq) -> seq { return ^^{ (\(r)).size() * 10 }; }
struct Two { constexpr int size() const { return 2; } };

// The written body as returned by X1, plus a member with a macro call.
consteval auto copy(std::meta::info proto) -> seq
{
  return as_class(proto, ^^{
    public:
      \(member_specification_tokens_of(class_definition_of(proto)))
      constexpr int added() const { return dbl!(a); }
  });
}

// (1) A macro in type position of the written body (spliced into the
// prototype, and again into the real class, which gets the tokens as
// written), and one in the returned tokens.
// (2) A member template whose body has a dependent receiver call: the
// rest of its block is deferred in the prototype and in the real class.
@copy struct P {
  int_ty!() a;
  template <class U> constexpr int get(U u) const { int x = u.size!(); return x + a; }
  constexpr int nondep() const { Two t; return t.size!() + dbl!(a); }
};
static_assert(std::meta::type_of(^^P::a) == ^^int);
static_assert(P{1}.get(Two{}) == 21);
static_assert(P{1}.nondep() == 22 && P{4}.added() == 8);

// The same in a class template: the prototype and the members are parsed
// per specialization (M6), the member template still defers.
template <class T>
@copy struct Box {
  T a;
  template <class U> constexpr int get(U u) const { int x = u.size!(); return x + a; }
  constexpr int nondep() const { Two t; return t.size!() + dbl!(a); }
};
static_assert(Box<int>{5}.get(Two{}) == 25);
static_assert(Box<long>{3}.nondep() == 26 && Box<short>{7}.added() == 14);

// (3) A raw-token macro declared after the class, used in a deferred
// region: rejected when the real class's member template is instantiated,
// as in an ordinary template.
@copy struct Late {
  int a;
  template <class U> constexpr int get(U u) const { return u.later!() + a; } // { dg-error "macro 'later' was not declared at the point of definition of the template" }
};
consteval auto later(seq, seq) -> seq { return ^^{ 1 }; }
constexpr int use_late = Late{1}.get(Two{});
// { dg-prune-output "in token sequence injected here" }
// { dg-prune-output "is declared here, after the template" }
// { dg-prune-output "in expansion of macro" }
