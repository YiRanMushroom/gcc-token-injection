// Token sequence literals in a class: member function bodies are saved
// as tokens first, and that scan must not balance the parentheses inside
// a literal.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
using std::meta::info;

struct S {
  static consteval info open (int n) { return ^^{ f ( ( \(n) }; }
  static consteval info close () { return ^^{ ) ] ) }; }
  static consteval info both () { return ^^{ \(open (1)) \(close ()) }; }
  consteval info member (info x) const { return ^^{ [ \(x) }; }
  static consteval info defarg (info x = ^^{ ( , }, info y = ^^{ > }) { return ^^{ \(x) \(y) }; }
  info nsdmi = ^^{ ) , ; };
  consteval S () {}
};
static_assert (S::defarg () == ^^{ ( , > });
static_assert (S ().nsdmi == ^^{ ) , ; });

static_assert (S::open (1) == ^^{ f ( ( 1 });
static_assert (S::close () == ^^{ ) ] ) });
static_assert (S::both () == ^^{ f ( ( 1 ) ] ) });
static_assert (S ().member (^^{ ) ; ( }) == ^^{ [ ) ; ( });

struct T {
  consteval {
    __report_tokens (^^{ ( { ) } });	// { dg-message "token sequence: \\( \\{ \\) \\}" }
  }
};
