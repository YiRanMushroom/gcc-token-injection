// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// A parameter-declaration of a function declarator whose declarator-id is
// qualified is a type-only context ([temp.res.general]/4.4.3): typename
// may be omitted before a splice-type-specifier, also outside templates.

#include <meta>

struct S { void fn (int); int g (int, long); static int h (int); S (int); };
void S::fn ([:^^int:]) {}
int S::g ([:^^int:] a, [:^^long:] b) { return a + b; }
int S::h ([:^^int:] a) { return a; }
S::S ([:^^int:]) {}

namespace N { void k (int); }
void N::k ([:^^int:]) {}

template <class T> struct Q { void m (int); };
template <class T> void Q<T>::m ([:^^int:]) {}

void u (typename [:^^int:]);
