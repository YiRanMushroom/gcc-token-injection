// Instantiation order for void decorators: class templates without void decorators keep lazy instantiation, also as template arguments and in type-ids, in a translation unit that has a decorated class template
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass -fdecorator-eager-instantiation" }

#include <meta>
#include <type_traits>
#include <vector>

consteval void nothing_fin(std::meta::info) { }
consteval std::meta::decorator_result nothing(std::meta::info) { return std::meta::on_finalize(^^nothing_fin); }
template <class T> @nothing struct Box { T v; };

template <class T> struct Z { static_assert(sizeof(T) != 1); T v; };

Z<char>* p;
using ZZ = Z<char>;
extern Z<char> z;
Z<char> make();
std::vector<Z<char>*> v;
static_assert(!std::is_same_v<Z<char>, int>);
template <class T> struct W { };
W<Z<char>> w;
Box<Z<char>*> b;
