// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro" }

// The importer does not include <meta>: std::meta::token_sequence is only
// reachable through the module.
import mt10;
int main() {
  if (fa(P{}) != 2) return 1;
  if (fb(P{}) != 20) return 2;
  if (fc(P{}) != 42) return 3;
  if (fd(P{}) != 52) return 4;
  if (fe(P{}) != 43) return 5;
  // Known deviation (KNOWN_ISSUES 500): a region read from a module is
  // parsed in the importer without the limit to the definition point, so
  // late(int), declared in the module after the template, is seen.
  if (ff(P{}) != 2) return 6;
  return 0;
}
