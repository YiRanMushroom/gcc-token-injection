// M6 — an access-specifier in tokens injected into a class template lasts until the next access-specifier written in the template, as it does outside templates
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

template <class T> struct S {
  T a;						// public
  consteval { queue_injection(^^{ private: T inj; }); }
  T b;						// { dg-message "private" }
  struct Tag {};				// { dg-message "private" }
  consteval { queue_injection(^^{ T inj2; }); }	// { dg-message "private" }
  static T f() { return T(); }			// { dg-message "private" }
public:
  T c;
  consteval { queue_injection(^^{ T inj3; protected: }); }
  T d;						// { dg-message "protected" }
public:
  T e;
};

// The same class written without a template.
struct N {
  int a;
  consteval { queue_injection(^^{ private: int inj; }); }
  int b;					// { dg-message "private" }
public:
  int c;
};

void use(S<int> s, N n) {
  s.a = 1;
  s.b = 1;		// { dg-error "private within this context" }
  S<int>::Tag t;	// { dg-error "private within this context" }
  s.inj2 = 1;		// { dg-error "private within this context" }
  S<int>::f();		// { dg-error "private within this context" }
  s.c = 1;
  s.inj3 = 1;
  s.d = 1;		// { dg-error "protected within this context" }
  s.e = 1;
  n.a = 1;
  n.b = 1;		// { dg-error "private within this context" }
  n.c = 1;
}
