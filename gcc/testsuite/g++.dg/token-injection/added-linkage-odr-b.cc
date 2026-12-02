// Second translation unit of added-linkage-odr.C: the members added here
// have bodies different from those of the first one, and it does not add
// only_in_a.

#include "added-linkage-odr.h"

int Shared::at_brace () const { return x + 200; }

consteval {
  std::meta::queue_injection (^^Shared, ^^{
    int later () const { return x + 2000; }
    static int counter () { static int n = 100; return ++n; }
  });
}

int
from_b (const Shared &s)
{
  return s.at_brace () + s.later () + Shared::counter ();
}

int
template_from_b (const Shared &s)
{
  return call_later (s);
}

int
at_brace_from_b (const Shared &s)
{
  return call_at_brace (s);
}
