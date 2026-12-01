// M6 — the body of a member function injected into a class template specialization is parsed only when the function is needed, like the definition of a member written in the template
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

// { dg-prune-output "In injected member" }

#include <meta>

template <class T> struct W {
  T v;
  consteval {
    queue_injection(^^{
      void sort() { v.no_such_member(); }		// { dg-error "request for member 'no_such_member'" }
      void never() { v.also_missing(); }
      auto deduced() { return v.missing_too(); }	// { dg-error "request for member 'missing_too'" }
      static constexpr int cx() { return T::nope; }	// { dg-error "'nope' is not a member of 'int'|is not a class" }
    });
    // { dg-message "in token sequence injected here" "" { target *-*-* } .-6 }
  }
};

W<int> w;			// fine: no body is needed
W<long> w2;

void use() {
  w.sort();			// { dg-message "required from here" }
}
decltype(w.deduced()) d;	// { dg-message "required from here" }
constexpr int c = W<int>::cx();	// { dg-message "required from here" }

// An explicit instantiation definition needs every body.
template <class T> struct E {
  T v;
  consteval { queue_injection(^^{ void f() { v.bad_in_explicit(); } }); }	// { dg-error "request for member 'bad_in_explicit'" }
  // { dg-message "in token sequence injected here" "" { target *-*-* } .-1 }
};
E<int> e;
template struct E<int>;		// { dg-message "required from here" }

// A virtual function is needed when the vtable is.
template <class T> struct V {
  T v;
  consteval { queue_injection(^^{ virtual void g() { v.bad_in_virtual(); } }); }	// { dg-error "request for member 'bad_in_virtual'" }
  // { dg-message "in token sequence injected here" "" { target *-*-* } .-1 }
  // { dg-message "required from here" "" { target *-*-* } .-2 }
};
V<int> vobj;
