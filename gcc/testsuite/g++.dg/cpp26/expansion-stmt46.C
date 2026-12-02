// C++26 P1306R5 - Expansion statements
// Calling a member function on the for-range-declaration outside of a
// template made the original decl TREE_ADDRESSABLE, and the gimplifier
// then emitted a clobber with error_mark_node type for it (ICE in
// useless_type_conversion_p with checking).
// { dg-do run { target c++17 } }
// { dg-options "" }

#include <array>
#include <tuple>

struct lit {
  const char *p;
  constexpr const char *c_str () const { return p; }
  constexpr lit self () const { return *this; }
  constexpr int len () const { int n = 0; while (p[n]) ++n; return n; }
};

constexpr lit arr[] = { { "a" }, { "bits" } };
constexpr std::array<lit, 2> sarr = { { { "abc" }, { "de" } } };
struct holder { lit l; };
constexpr holder harr[] = { { { "xy" } }, { { "z" } } };

const char *
f1 ()
{
  template for (constexpr lit n : arr)		// { dg-warning "'template for' only available with" "" { target c++23_down } }
    return n.c_str ();
  return nullptr;
}

const char *
f2 ()
{
  template for (lit n : arr)			// { dg-warning "'template for' only available with" "" { target c++23_down } }
    return n.c_str ();
  return nullptr;
}

int
f3 ()
{
  int r = 0;
  template for (constexpr lit n : arr)		// { dg-warning "'template for' only available with" "" { target c++23_down } }
    r += n.self ().len ();
  return r;
}

int
f4 ()
{
  int r = 0;
  template for (auto n : std::tuple<lit, lit> { { "abc" }, { "d" } })	// { dg-warning "'template for' only available with" "" { target c++23_down } }
    r += n.len ();
  return r;
}

int
f5 ()
{
  int r = 0;
  template for (constexpr lit n : sarr)		// { dg-warning "'template for' only available with" "" { target c++23_down } }
    r += n.len ();
  return r;
}

int
f6 ()
{
  int r = 0;
  template for (const auto [l] : harr)		// { dg-warning "'template for' only available with" "" { target c++23_down } }
    r += l.len () + (&l)->len ();
  return r;
}

template <typename T>
int
f7 ()
{
  int r = 0;
  template for (constexpr lit n : arr)		// { dg-warning "'template for' only available with" "" { target c++23_down } }
    r += n.len ();
  template for (lit n : arr)			// { dg-warning "'template for' only available with" "" { target c++23_down } }
    r += n.len ();
  return r;
}

int
main ()
{
  if (f1 ()[0] != 'a' || f2 ()[0] != 'a')
    __builtin_abort ();
  if (f3 () != 5 || f4 () != 4 || f5 () != 5 || f6 () != 6)
    __builtin_abort ();
  if (f7<int> () != 10)
    __builtin_abort ();
}
