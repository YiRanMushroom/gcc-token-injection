// { dg-do compile { target c++26 } }
// { dg-additional-options "-fmodules -freflection -ftoken-injection -fmetaclass -ftoken-reflections" }

module;
#include <meta>
export module m_imp;
// { dg-module-cmi m_imp }
export import other9;
using namespace std::meta;
consteval decorator_result widen(info f) {
  token_sequence body = body_tokens_of(function_body_of(f));
  remove(f);
  return define_outside(^^{ export long \id(identifier_of(f)) (long x) \tokens(body) });
}
export @widen int twice(int x) { return 2 * x; }
