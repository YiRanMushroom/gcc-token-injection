// A decorated inline static data member with an initializer in a class
// that is not a template: the prototype in the reserved class is not
// emitted (was an ICE in varpool_node::get from c_parse_final_cleanups).
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using seq = std::meta::token_sequence;
consteval seq same(std::meta::info p) { return declaration_tokens_of(p); }

struct S { @same static constexpr int m = 1; };
struct T { @same static inline int m = 2; };
struct U { @same static inline int unused = 3; };

int main() {
  if (S::m != 1 || T::m != 2)
    __builtin_abort ();
  const int *p = &T::m;
  if (*p != 2)
    __builtin_abort ();
}
