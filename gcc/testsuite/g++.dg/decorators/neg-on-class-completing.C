// on_class_completing: a metafunction run at the closing brace cannot redefine the class; on_class_completing applies to decorators of members; a decorator must return a result (there are no void decorators)
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval decorator_result redef_cls(info) { return redefine(^^{ struct Z { }; }); }
consteval decorator_result m(info) { return on_class_completing(^^redef_cls); }

struct A {
  @m void f();  // { dg-error "cannot 'redefine' the class" }
};

consteval decorator_result ns_level(info) { return on_class_completing(^^redef_cls); }
@ns_level int g;  // { dg-error "'on_class_completing' applies to a decorator of a member" }

consteval void old_style(info) { }
@old_style int h;  // { dg-error "a decorator must return 'std::meta::decorator_result'; use 'keep\\(\\)' or 'on_finalize\\(...\\)'" }

template <class T>
struct B {
  @m void f();  // { dg-error "cannot 'redefine' the class" }
};
B<int> b;
