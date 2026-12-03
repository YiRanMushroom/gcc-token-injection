// A module whose entities modrefl-2_e.C exports with add_module_export (export using).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

export module mr2dep2;
// { dg-module-cmi mr2dep2 }
export int dep2() { return 9; }
export namespace d2 { int g() { return 3; } }
