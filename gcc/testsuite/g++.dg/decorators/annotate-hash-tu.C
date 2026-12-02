// annotate and query-driven completion, two translation units: one completes Box<long> itself, the other only uses std::hash<Box<long>> on a reference; both select the annotation-keyed partial specialization and agree
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }
// { dg-additional-sources "annotate-hash-tu2.cc" }

#include "annotate-hash.h"
#include <cstdio>

int main() {
  Box<long> b{4, 1};
  std::size_t here = std::hash<Box<long>>{}(b);
  std::size_t there = tu2(b);
  std::printf("%zu %zu\n", here, there);
  if (here != 42 || there != here)
    __builtin_abort();
}
// { dg-output "42 42" }
