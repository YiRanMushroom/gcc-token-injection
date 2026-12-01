// P4380R1 §3.10, project form (receiver macro) — t.name!(...) inside a template, with a type-dependent t, is expanded when the template is parsed
// PROJECT DESIGN (milestones-r1.md M7): the name is found by ordinary lookup
// and the receiver is passed as tokens, so nothing depends on the receiver's
// type; the invocation is expanded once, at the template definition, and the
// expansion is ordinary dependent code (as for M4 macros, m6/macro-in-template.C).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection -fproc-macro" }

#include <meta>

using seq = std::meta::token_sequence;

consteval auto size(seq receiver, seq) -> seq { return ^^{ (\(receiver)).size() }; }
consteval auto plus(seq receiver, seq args) -> seq { return ^^{ ((\(receiver)) + (\(args))) }; }
consteval auto ntok(seq receiver, seq) -> seq { return ^^{ \(receiver.size()) }; }

struct Two { constexpr int size() const { return 2; } };
struct Five { constexpr int size() const { return 5; } };

// The important case: one template, several receiver types.
template <class T>
constexpr int size_of(const T& t) { return t.size!(); }
static_assert(size_of(Two{}) == 2);
static_assert(size_of(Five{}) == 5);

// Pointer, member of a dependent object, generic lambda.
template <class T>
constexpr int through(const T* p) { return (*p).size!() + p->size(); }
constexpr Two two;
static_assert(through(&two) == 4);

template <class T>
struct Holder {
  T held;
  constexpr int n() const { return held.size!(); }
  constexpr int m() const { return this->held.size!(); }
};
static_assert(Holder<Five>{}.n() == 5 and Holder<Five>{}.m() == 5);

constexpr auto lam = [](auto v, auto w) { return v.plus!(w); };
static_assert(lam(1, 2) == 3);
static_assert(lam(1.5, 2) == 3.5);

// The macro runs once per invocation in the source, not per specialization,
// and sees the tokens `t`, whatever T is.
template <class T>
constexpr int tokens(T t) { return t.ntok!(); }
static_assert(tokens(0) == 1 and tokens(Two{}) == 1);

// An error in the macro call is reported at the definition, without any
// instantiation; an error in the dependent expansion at instantiation.
template <class T>
int never_instantiated(T t) {
  return t.no_such_macro!();
}
template <class T>
constexpr int needs_size(T t) { return t.size!(); }
constexpr int bad = needs_size(0);

// The macro must be declared before the template that uses it; it is not
// looked up again at instantiation and ADL does not apply.
template <class T>
constexpr int early(T t) { return t.later!(); }
consteval auto later(seq receiver, seq) -> seq { return receiver; }

// Selecting an implementation by the type of `t` at instantiation is not
// possible for a raw-token macro; that is what m8/dependent.C does.

// { dg-error "expression macro call 'no_such_macro!' with type-dependent arguments o" "" { target *-*-* } 54 }
// { dg-error "request for member 'size' in 't', which is of non-class type 'int'" "" { target *-*-* } 13 }
// { dg-error "expression macro call 'later!' with type-dependent arguments or object" "" { target *-*-* } 63 }
