// Symbol names of added members: members that the class's own
// on_finalize metafunction adds after the class is complete carry their
// content tag too (a hidden friend, a member function, a static data
// member), also for a specialization of a class template decorated after
// its template-head.
// { dg-do run { target c++26 } }
// { dg-additional-options "-fmetaclass -O0 -save-temps" }

#include <meta>
#include <cstddef>
using namespace std::meta;

consteval void
add_hash (info cls)
{
  queue_injection (cls, ^^{
    friend std::size_t hash (const \(cls) &v) { return v.x * 2; }
    int twice () const { return 2 * x; }
    static inline int later = 5;
  });
}

consteval decorator_result
hashable (info)
{
  return on_finalize (^^add_hash);
}

@hashable struct P { int x; };
template <class T> @hashable struct Q { T x; };

int
main ()
{
  P p { 3 };
  Q<int> q { 4 };
  if (hash (p) != 6 || hash (q) != 8 || p.twice () != 6 || q.twice () != 8
      || P::later != 5 || Q<int>::later != 5)
    __builtin_abort ();
}

// { dg-final { scan-assembler "_Z4hashB19inj\[0-9a-f\]{16}RK1P:" } }
// { dg-final { scan-assembler "_ZNK1P5twiceB19inj\[0-9a-f\]{16}Ev:" } }
// { dg-final { scan-assembler "_ZN1P5laterB19inj\[0-9a-f\]{16}E:" } }
// { dg-final { scan-assembler "_ZNK1QIiE5twiceB19inj\[0-9a-f\]{16}Ev:" } }
