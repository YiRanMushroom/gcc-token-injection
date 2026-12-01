// std::meta::id and std::meta::str_lit reject pieces that are not strings
// or integers, and results that are not identifiers.  The errors point at
// the call, not into <meta>.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
using namespace std::meta;

constexpr auto a = id (1, "x");		// { dg-error "the first argument must be a string" }
constexpr auto b = id ("a b");		// { dg-error "'a b' is not a valid identifier" }
constexpr auto c = id ("int");		// { dg-error "'int' is not a valid identifier" }
constexpr auto d = id ();		// { dg-error "'' is not a valid identifier" }
constexpr auto e = id ("1x");		// { dg-error "not a valid identifier" }
constexpr auto f = id ("x", -1);	// { dg-error "'x-1' is not a valid identifier" }
constexpr auto g = id ("x", ^^int);	// { dg-error "arguments must be strings or integers" }
constexpr auto h = str_lit (nullptr);	// { dg-error "cannot become a token" }
constexpr auto i = str_lit (L"wide");	// { dg-error "only ordinary and UTF-8 strings" }
