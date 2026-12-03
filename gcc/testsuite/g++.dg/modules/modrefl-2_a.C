// A module that modrefl-2_e.C re-exports with add_module_export (export import).
// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

export module mr2dep;
// { dg-module-cmi mr2dep }
export int dep_fn() { return 5; }
