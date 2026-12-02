// X2 — prototypes live in reserved scopes, so prototype and real class (and every chain stage and specialization) mangle differently; two translation units with the same classes link
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }
// { dg-additional-sources "mangle-tu2.cc" }

#include "mangle.h"

int main() {
  // 101 + 8 + 7 + 202 + (100 + sizeof(int)) + (100 + sizeof(long)) + 103
  int expected = 101 + 8 + 7 + 202 + 100 + int(sizeof(int)) + 100
		 + int(sizeof(long)) + 103;
  if (sum() != expected or tu2() != expected)
    __builtin_abort();
  // The real class's static data member and the prototype's are distinct.
  ++geo::Point::count;
  if (*geo::Point::count_proto() != 7 or geo::Point::count != 9)
    __builtin_abort();
}
