// X2 — the members that decorators add to the open class (also in a chain, per specialization, in a nested class) mangle as members of the class, the same in every translation unit; two translation units with the same classes link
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
  // The added static data member and the written one are distinct.
  ++geo::Point::count_fwd1;
  if (*geo::Point::count_ptr1() != 7 or geo::Point::count_fwd1 != 9)
    __builtin_abort();
}
