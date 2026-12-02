// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

import ex;
static_assert(B_out == 11);
// The function injected without export is not visible here.
int not_exported() { return 50; }
int main() {
  if (not_exported() != 50)
    return 2;
  if (from_qi() != 2 || FromMacro{}.v != 3 || exns::g() != 4 || sum() != 13)
    return 1;
  return 0;
}
