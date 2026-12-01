// The builtins behind std::meta::id and std::meta::str_lit reject pieces
// that are not strings or integers, and results that are not identifiers.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>

constexpr auto a = __builtin_token_id (1, "x");	// { dg-error "argument 1 of '__builtin_token_id' must be a string" }
constexpr auto b = __builtin_token_id ("a b");	// { dg-error "'a b' is not a valid identifier" }
constexpr auto c = __builtin_token_id ("int");	// { dg-error "'int' is not a valid identifier" }
constexpr auto d = __builtin_token_id ();	// { dg-error "'' is not a valid identifier" }
constexpr auto e = __builtin_token_id ("1x");	// { dg-error "not a valid identifier" }
constexpr auto f = __builtin_token_id ("x", -1);	// { dg-error "'x-1' is not a valid identifier" }
constexpr auto g = __builtin_token_id ("x", ^^int);	// { dg-error "must be a string or an integer" }
constexpr auto h = __builtin_token_str_lit (nullptr);	// { dg-error "must be a string or an integer" }
