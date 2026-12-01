// P4380R1 §2.5 — access specifiers in injected tokens stay in effect after the injection
// M3 interim: token sequences have type std::meta::info and are joined with
// __builtin_token_concat until the M2 library (token_sequence, +=, list_builder,
// tokenize, stringize) is merged.
// The paper injects `public:` at the head of member sequences (§2.5, §2.7,
// §2.8, §2.9): the label behaves exactly as if written in place.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

struct S {
  consteval {
    queue_injection(^^{ private: int secret = 1; });
  }
  int also_private = 2;
public:
  int visible = 3;
};

S s;
int a = s.visible;
int b = s.secret;         // { dg-error "" }
int c = s.also_private;   // { dg-error "" }

// The paper's form: a class whose default access is private, members injected
// after `public:`.
class K {
  int hidden = 0;
  consteval {
    queue_injection(^^{
    public:
      int shown = 1;
    });
  }
};
K k;
int d = k.shown;
int e = k.hidden;         // { dg-error "" }
