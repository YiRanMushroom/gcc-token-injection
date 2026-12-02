// std::meta::at_runtime in two translation units: the statements of both run (each TU has its own generated variables, with internal linkage)
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }
// { dg-additional-sources "at-runtime-tu2.cc" }

#include <meta>
#include <cstdio>

int tu_mask = 0;

consteval { std::meta::at_runtime(^^{ tu_mask |= 1; }); }

int main() {
  std::printf("mask %d\n", tu_mask);
  if (tu_mask != 3)
    __builtin_abort();
}
// { dg-output "mask 3" }
