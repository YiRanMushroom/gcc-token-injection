// project extension (milestones-r1.md M4) — errors in tokens given to immediate_injection: reported at the literal with a note at the call; what the rest of the block does afterwards
// PROJECT DESIGN (milestones-r1.md M4).  Diagnostics follow §2.11 as for
// queued injection (m3/inject-ill-formed.C): the error points into the
// literal, a note names the injecting call.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

namespace syntax {
  consteval {
    std::meta::immediate_injection(^^{ int = ; });
//
  }
}

namespace semantic {
  consteval {
    std::meta::immediate_injection(^^{ constexpr int v = undeclared; });
    std::meta::immediate_injection(^^{ constexpr int ok = 1; });
    std::meta::immediate_injection(^^{ constexpr int ok = 2; });
  }
}

// Tokens built elsewhere: the error is where the tokens were written.
consteval auto bad_decl() -> std::meta::token_sequence {
  return ^^{ struct Half { int a; };  int Half::missing = 0; };
}
namespace built { consteval { std::meta::immediate_injection(bad_decl()); } }

// Each call must be complete on its own: an immediate injection cannot
// leave a construct open for the next call (with a queue one can at least
// ask the question, m3/inject-partial-pieces.C; here there is no "later").
namespace partial {
  consteval {
    std::meta::immediate_injection(^^{ constexpr int a = });
    std::meta::immediate_injection(^^{ 1; });
  }
}

// Wrong kind of construct for the place.
struct Cls {
  consteval { std::meta::immediate_injection(^^{ namespace n { } }); }
  consteval { std::meta::immediate_injection(^^{ return; }); }
};
void fn() {
  consteval { std::meta::immediate_injection(^^{ public: }); }
}

// DECISION NEEDED: after an error in immediately injected tokens, does the consteval block go on?
// The call cannot return a status (it is void) and the error is an ordinary
// compile error, not an exception.  Assumed: the evaluation continues, so
// that later independent errors are reported too; nothing can catch it.
namespace goes_on {
  consteval {
    try {
      std::meta::immediate_injection(^^{ int = ; });
    } catch (...) {
      throw "not reached: a parse error is not an exception";
    }
    std::meta::immediate_injection(^^{ constexpr int still_injected = 1; });
  }
  static_assert(still_injected == 1);
}

// Arguments.
consteval {
  std::meta::immediate_injection();
  std::meta::immediate_injection("int v;");
  std::meta::immediate_injection(^^int);
}
// An empty sequence injects nothing.
consteval { std::meta::immediate_injection(^^{ }); }

// Without -ftoken-injection the function is not declared: m3's flag test
// covers the family.
// TODO(diag): "in tokens injected here" note wording and location.

// Expected diagnostics, as the compiler reports them (line numbers are absolute).
// { dg-message "in token sequence injected here" "" { target *-*-* } 12 }
// { dg-error "expected unqualified-id before '=' token" "" { target *-*-* } 12 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 19 }
// { dg-error "'undeclared' was not declared in this scope" "" { target *-*-* } 19 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 21 }
// { dg-error "redefinition of 'constexpr const int semantic::ok'" "" { target *-*-* } 21 }
// { dg-message "'constexpr const int semantic::ok' previously defined here" "" { target *-*-* } 20 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 29 }
// { dg-error "'int built::Half::missing' is not a static data member of 'struct buil" "" { target *-*-* } 27 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 36 }
// { dg-error "expected primary-expression at end of input" "" { target *-*-* } 36 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 37 }
// { dg-error "expected unqualified-id before numeric constant" "" { target *-*-* } 37 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 43 }
// { dg-error "expected unqualified-id before 'namespace'" "" { target *-*-* } 43 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 44 }
// { dg-error "expected unqualified-id before 'return'" "" { target *-*-* } 44 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 47 }
// { dg-error "expected primary-expression before 'public'" "" { target *-*-* } 47 }
// { dg-message "in token sequence injected here" "" { target *-*-* } 57 }
// { dg-error "expected unqualified-id before '=' token" "" { target *-*-* } 57 }
// { dg-error "too few arguments to function 'consteval void std::meta::immediate_inj" "" { target *-*-* } 68 }
// { dg-message "declared here" "" { target *-*-* } 0 }
// { dg-error "could not convert '.const char...int v;.' from 'const char.' to 'std::" "" { target *-*-* } 69 }
// { dg-error "could not convert '..int' from 'std::meta::info' to 'std::meta::token_" "" { target *-*-* } 70 }
