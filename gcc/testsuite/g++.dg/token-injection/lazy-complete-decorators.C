// Deferred class completion with member decorators: on_class_completing
// metafunctions run when the class is completed (at its first use), so
// they see the members added from outside before that; on_finalize and
// on_definition run after it.
// { dg-do run { target c++26 } }
// { dg-additional-options "-fmetaclass" }

#include <meta>
#include <string_view>

using namespace std::meta;

struct counted_tag { };

consteval decorator_result
add_count (info cls)
{
  int k = 0;
  for (info m : nonstatic_data_members_of (cls, access_context::unchecked ()))
    ++k;
  return add_members (^^{ static constexpr int n = \(k); });
}

consteval decorator_result
count_fields (info)
{
  return on_class_completing (^^add_count);
}

consteval void
fin (info)
{
  queue_injection (^^{ constexpr int fin_seen = 1; });
}

consteval decorator_result
mark_fin (info)
{
  return on_finalize (^^fin);
}

struct W {
  @count_fields int a;
  @mark_fin int b () const { return n; }
};

// Added before the first use: on_class_completing counts it.
consteval { queue_injection (^^W, ^^{ int extra; }); }

static_assert (W::n == 2);		// completes W

int
main ()
{
  W w {};
  if (w.b () != 2 || fin_seen != 1)
    __builtin_abort ();
}
