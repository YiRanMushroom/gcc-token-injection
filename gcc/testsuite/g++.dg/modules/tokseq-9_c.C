// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fmetaclass -ftoken-reflections" }

import m_imp;
int main() { return twice(21L) == 42 && twice(1.0) == 1 ? 0 : 1; }
