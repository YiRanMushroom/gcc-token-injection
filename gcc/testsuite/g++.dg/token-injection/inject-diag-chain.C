// P4380R1 §2.11 — the note chain for nested injections, for member function bodies parsed late, and for injections into a namespace
// M3 interim: token sequences have type std::meta::info until the M2 library
// (token_sequence) is merged.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

// An injection made by a consteval block that was itself injected: one note
// per level, innermost first.
constexpr auto inner = ^^{ int a = undeclared_a; };	// { dg-error "'undeclared_a' was not declared" }
struct S {
  consteval {
    queue_injection(^^{					// { dg-message "in token sequence injected here" }
      consteval { queue_injection(inner); }		// { dg-message "in token sequence injected here" }
    });
  }
};

// The body of an injected member function is parsed when the class is
// complete, after the injection itself is over.
struct L {
  consteval {
    queue_injection(^^{					// { dg-message "in token sequence injected here" }
      int f() { return undeclared_b; }			// { dg-error "'undeclared_b' was not declared" }
      int g(int x = undeclared_c);			// { dg-error "'undeclared_c' was not declared" }
      int m = undeclared_d;				// { dg-error "'undeclared_d' was not declared" }
    });
  }
};

// Into a namespace, from a function body.
namespace N {}
void h() {
  consteval {
    queue_injection(^^N, ^^{ int v = undeclared_e; });	// { dg-error "'undeclared_e' was not declared" }
    // { dg-message "in token sequence injected here" "" { target *-*-* } .-1 }
    queue_injection(^^{ undeclared_f(); });		// { dg-error "'undeclared_f' was not declared" }
    // { dg-message "in token sequence injected here" "" { target *-*-* } .-1 }
  }
}

// Each injection must be complete declarations or statements: the next
// injection does not continue the previous one.
namespace V {
  consteval {
    queue_injection(^^{ int w = 1 });			// { dg-error "expected" }
    // { dg-message "in token sequence injected here" "" { target *-*-* } .-1 }
    queue_injection(^^{ ; });
  }
}
