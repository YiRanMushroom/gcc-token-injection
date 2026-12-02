// Shared by added-linkage-odr.C, added-linkage-odr-O2.C and
// added-linkage-odr-b.cc: a class of the global module, an inline function
// with external linkage and a function template that call a member each
// translation unit adds itself.

#include <meta>

struct Shared {
  int x = 10;
  consteval {
    // Added at the closing brace: the same name in both translation units,
    // different bodies (see ADDED_BODY in each file).
    std::meta::queue_injection (^^{ int at_brace () const; });
  }
};

// An inline function with external linkage that calls an added member.
inline int
call_at_brace (const Shared &s)
{
  return s.at_brace ();
}

template <class T>
int
call_later (const T &t)
{
  return t.later ();
}
