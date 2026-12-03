// A namespace-scope function replaced by its own decorator in a module
// interface whose name is also bound by an imported module (a binding
// vector): the declaration is taken out of this translation unit's slot.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fmetaclass -ftoken-reflections" }

export module other9;
// { dg-module-cmi other9 }
export int twice(double) { return 1; }
