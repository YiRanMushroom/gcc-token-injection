// std::meta::deannotate removes every annotation equal to a value (same type and value), written in the source or added by annotate; a value that is not there is a no-op; annotate (e, v, true) adds an equal annotation again and deannotate then removes all of them; values computed before keep their answers
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

struct tag { int v; };

consteval int count(info r, int v) {
  int n = 0;
  for (info a : annotations_of_with_type(r, ^^tag))
    if (extract<tag>(a).v == v)
      ++n;
  return n;
}

// Written in the source.
struct [[=tag{1}, =tag{2}, =3]] S { };
static_assert(annotations_of(^^S).size() == 3);
constexpr bool had1 = count(^^S, 1) == 1;
consteval { deannotate(^^S, reflect_constant(tag{1})); }
static_assert(annotations_of(^^S).size() == 2);
static_assert(count(^^S, 1) == 0 && count(^^S, 2) == 1);
static_assert(had1);
// Not there (another value, another type): nothing.
consteval {
  deannotate(^^S, reflect_constant(tag{7}));
  deannotate(^^S, reflect_constant(3L));
}
static_assert(annotations_of(^^S).size() == 2);
consteval { deannotate(^^S, reflect_constant(3)); }
static_assert(annotations_of(^^S).size() == 1);
static_assert(extract<tag>(annotations_of(^^S)[0]).v == 2);

// Added by annotate; the others keep their order.
struct U { };
consteval {
  annotate(^^U, reflect_constant(tag{5}));
  annotate(^^U, reflect_constant(tag{6}));
  annotate(^^U, reflect_constant(tag{7}));
}
consteval { deannotate(^^U, reflect_constant(tag{6})); }
static_assert(annotations_of(^^U).size() == 2);
static_assert(extract<tag>(annotations_of(^^U)[0]).v == 5);
static_assert(extract<tag>(annotations_of(^^U)[1]).v == 7);
// Seen later in the same evaluation.
consteval {
  deannotate(^^U, reflect_constant(tag{5}));
  if (count(^^U, 5) != 0)
    throw "still there";
}

// allow_duplicates: added twice; a checked annotate does not add a third;
// deannotate removes all equal ones.
struct D { };
consteval {
  annotate(^^D, reflect_constant(tag{1}), true);
  annotate(^^D, reflect_constant(tag{1}), true);
}
static_assert(annotations_of(^^D).size() == 2);
consteval { annotate(^^D, reflect_constant(tag{1})); }
static_assert(annotations_of(^^D).size() == 2);
consteval { deannotate(^^D, reflect_constant(tag{1})); }
static_assert(annotations_of(^^D).size() == 0);
// A written annotation and an added duplicate of it.
struct [[=tag{4}]] D2 { };
consteval { annotate(^^D2, reflect_constant(tag{4}), true); }
static_assert(count(^^D2, 4) == 2);
consteval { deannotate(^^D2, reflect_constant(tag{4})); }
static_assert(count(^^D2, 4) == 0);

// Variables, functions, namespaces, data members, enumerators.
[[=1]] int var;
[[=1]] void fn();
namespace [[=1]] N { }
struct M { [[=1]] int m; [[=1]] int k; };
enum E { e [[=1]] };
consteval {
  deannotate(^^var, reflect_constant(1));
  deannotate(^^fn, reflect_constant(1));
  deannotate(^^N, reflect_constant(1));
  deannotate(^^M::m, reflect_constant(1));
  deannotate(^^e, reflect_constant(1));
}
static_assert(annotations_of(^^var).empty());
static_assert(annotations_of(^^fn).empty());
static_assert(annotations_of(^^N).empty());
static_assert(annotations_of(^^M::m).empty());
static_assert(annotations_of(^^M::k).size() == 1);
static_assert(annotations_of(^^e).empty());

// From a decorator.
consteval void untag_fin(info r) { deannotate(r, reflect_constant(tag{9})); }
consteval std::meta::decorator_result untag(std::meta::info) { return std::meta::on_finalize(^^untag_fin); }
@untag struct [[=tag{9}, =tag{8}]] V { };
static_assert(count(^^V, 9) == 0 && count(^^V, 8) == 1);

// Per-instantiation decorator: each specialization strips what the
// template wrote.
template <class T> @untag struct [[=tag{9}, =tag{8}]] Box { T v; };
static_assert(count(^^Box<int>, 9) == 0 && count(^^Box<int>, 8) == 1);
static_assert(count(^^Box<long>, 9) == 0);

// A written scalar annotation is equal to the same value added by annotate.
struct [[=3]] S3 { };
consteval { annotate(^^S3, reflect_constant(3)); }
static_assert(annotations_of(^^S3).size() == 1);
