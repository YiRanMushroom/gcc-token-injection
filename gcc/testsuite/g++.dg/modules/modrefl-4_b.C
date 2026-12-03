// An importer of the wrapper module of modrefl-4_a.C, without the header.
// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fproc-macro -fmetaclass" }

import lib;

int main() {
  if (lib::add(1, 2) != 3) return 1;
  if (lib::add(1.0, 2.0) != 3.5) return 2;
  lib::Point p{1, 2};
  if (p.y != 2) return 3;
  if (lib::Box<int>{5}.get() != 5) return 4;
  if (lib::zero<int> != 3) return 5;
  if (lib::green != 1 || lib::Color::blue != 2) return 6;
  if (lib::Mode::off == lib::Mode::on) return 7;
  lib::Int i = 7;
  if (lib::detail::helper() != 42) return 8;
  if (lib::dalias::helper() != 42) return 9;
  if (lib::detail::deeper::deep() != 43) return 10;
  static_assert(lib::Small<int> && !lib::Small<double>);
  if (lib::twice(4) != 8) return 11;
  if (lib::counter != 10) return 12;
  wrap::Point q{3, 4};
  if (q.x != 3 || wrap::dalias::helper() != 42) return 13;
  if (wrap::not_wrapped() != 0) return 14;
  if (wrap::from_class_body() != 44) return 15;
  if (lib::from_function_body() != 45) return 16;
  return 0;
}
