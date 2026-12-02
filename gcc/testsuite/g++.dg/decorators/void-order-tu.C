// Instantiation order for void decorators, two translation units: one completes Box<long> itself, the other only uses std::hash<Box<long>>; both use the injected specialization
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass -fdecorator-eager-instantiation" }
// { dg-additional-sources "void-order-tu2.cc" }

#include "void-order-tu.h"
#include <cstdio>

int main() {
  Box<long> b{4};
  std::size_t here = std::hash<Box<long>>{}(b) + hash_of(b);
  std::size_t there = tu2(b);
  std::printf("%zu %zu\n", here, there);
  if (here != 82 || there != here)
    __builtin_abort();
}
// { dg-output "82 82" }
