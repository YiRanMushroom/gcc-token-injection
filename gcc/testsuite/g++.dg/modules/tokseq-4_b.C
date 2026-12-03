// { dg-module-do run { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fmetaclass" }

#include <meta>
import tm;
using namespace std::meta;

static_assert(TA<int>{}.z == 3);
static_assert(TA<long>{}.z == 3);
static_assert(TI<char>::inst == 2);
struct D : Root {};
static_assert(D::derived_from_root == 1);
struct DT : RootT<int> {};
static_assert(DT::derived_from_root == 1);
template <class T> struct DTT : Root { T x; };
static_assert(DTT<int>::derived_from_root == 1);
static_assert(members_of(^^R, access_context::unchecked()).size() >= 1);
template <class T> concept has_first = requires (T t) { t.first(); };
static_assert(!has_first<R>);
static_assert(R{}.second() == 2);
template <class T> concept has_gone = requires { typename T::gone_t; };
static_assert(!has_gone<R2>);
static_assert(R2{}.keep == 4);
int fx = fid(1);
static_assert(used_fid);
int main() {}
