// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fmetaclass" }

#include <meta>
import deco;
using namespace std::meta;

@add_z @count struct A { int a; long b; };
static_assert(A::n == 3);
@outside struct B {};
static_assert(B_out == 11);
@outside int f() { return 1; }
static_assert(f_out == 11);
@completing struct C { int c; };
static_assert(C::completed);
@on_def int g();
int g() { return 2; }
static_assert(g_defined);
@finalize struct Fz {};
static_assert(Fz_fin == 12);
template <class T> @add_z struct TA { T t; };
static_assert(TA<int>{}.z == 3);
@per_inst template <class T> struct TI { T a, b; };
static_assert(TI<char>::inst == 2);
@value_is{} struct DM { int q; };
static_assert(DM_out == 11);
static_assert(DM{}.z == 3);

// the class modified in the module
// (gone, a member function since adversarial round 1 (rule 7: a
// non-static data member cannot be discarded), was discarded after
// completion: its name is unbound)
static_assert(Mod::n == 2);	// x and z (gone is a member function)
static_assert(sizeof(Mod) >= sizeof(Extra) + 2 * sizeof(int));
static_assert(is_base_of_type(^^Extra, ^^Mod));
static_assert(nonstatic_data_members_of(^^Mod, access_context::unchecked()).size() == 2);
// (An importer still finds the name gone: KNOWN_ISSUES 452.)
static_assert(annotations_of(^^Mod).size() == 1);
static_assert([: constant_of(annotations_of(^^Mod)[0]) :] == 42);

// on_derived attached in the module
struct D1 : Root {};
static_assert(D1::registered_as[0] == 'D');

// annotate of imported entities in the importer (removing an annotation is
// only for the entity's own decorators)
consteval { annotate(^^Extra, reflect_constant(7)); }
static_assert(annotations_of(^^Extra).size() == 1);

// metafunctions in a consteval block
consteval {
  if (nonstatic_data_members_of(^^A, access_context::unchecked()).size() != 3) throw "x";
  queue_injection(^^{ constexpr int from_block = 9; });
}
static_assert(from_block == 9);

// template with consteval block
static_assert(Box<int>::size == sizeof(int));
static_assert(Box<long>{3}.twice() == 6);

int main() {
  Mod m;
  if (m.ev() != 5 || m.x != 1 || m.z != 3) return 1;
  return 0;
}
