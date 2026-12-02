// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fmetaclass -ftoken-reflections" }

#include <meta>
import sb8;
using namespace std::meta;
static_assert(v == 7);
constexpr int bs = body_tokens_of(function_body_of(^^f)).size(); // { dg-error "function has no body written in this translation unit" }
constexpr int is = initializer_tokens_of(^^v).size(); // { dg-error "the initializer is not recorded" }
int g = gone(1); // { dg-error "'gone' was not declared in this scope" }
