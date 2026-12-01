// M6 — injection at instantiation: what does not work, and that errors carry both the instantiation and the injection context
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

// The block's access applies to what it injects.
template <class T> class Acc {
  consteval { queue_injection(^^{ T priv() const { return 1; } }); }	// { dg-message "declared private here" }
public:
  consteval { queue_injection(^^{ T pub() const { return priv(); } }); }
};
int a1 = Acc<int>().pub();
int a2 = Acc<int>().priv();	// { dg-error "is private within this context" }

// Template parameter packs and function parameter packs are not visible by
// name in injected tokens.
template <class... Ts> struct Pk {
  consteval { queue_injection(^^{ static constexpr int n = sizeof...(Ts); }); }	// { dg-error "'Ts' has not been declared" }
  // { dg-message "in token sequence injected here" "" { target *-*-* } .-1 }
};
int pk = Pk<int, char>::n;	// { dg-message "required from here" }

template <class... Ts> int fp(Ts... ts) {
  consteval { queue_injection(^^{ return (ts + ...); }); }	// { dg-error "" }
  // { dg-message "in token sequence injected here" "" { target *-*-* } .-1 }
}
int fpv = fp(1, 2);

// A break outside a loop stays an error (inside one: template-loop-context.C).
template <class T> int lp(T n) {
  if (n) { consteval { queue_injection(^^{ break; }); } }	// { dg-error "break statement not within loop or switch" }
  // { dg-message "in token sequence injected here" "" { target *-*-* } .-1 }
  return 0;
}
int lpv = lp(1);

// Ill-formed tokens are a hard error of the instantiation.
template <class T> struct Bad {
  consteval { queue_injection(^^{ typename T::type m; }); }	// { dg-error "is not a class, namespace, or enumeration" }
  // { dg-message "in token sequence injected here" "" { target *-*-* } .-1 }
};
Bad<int> bad;
struct HasType { using type = int; };
Bad<HasType> good;

// A template that is never instantiated queues nothing.
template <class U>
struct Unused {
  consteval { queue_injection(^^{ this is never parsed }); }
};
