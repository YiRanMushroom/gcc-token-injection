// on_class_completing: a metafunction run in the work queue must return void or a decorator_result (there is no redefine and no token_sequence shorthand); on_class_completing applies to decorators of class definitions and of members; a decorator must return a result (there are no void decorators)
// { dg-do compile }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>

using namespace std::meta;

consteval token_sequence tokens_cls(info) { return ^^{ struct Z { }; }; }
consteval decorator_result m(info) { return on_class_completing(^^tokens_cls); }

struct A {
  @m void f();  // { dg-error "a metafunction run by a decorator result must return 'void' or 'std::meta::decorator_result'" }
};

consteval decorator_result ns_level(info) { return on_class_completing(^^tokens_cls); }
@ns_level int g;  // { dg-error "'on_class_completing' applies to a decorator of a class definition or of a member" }

consteval void old_style(info) { }
@old_style int h;  // { dg-error "a decorator must return 'std::meta::decorator_result', not 'void'; use 'keep\\(\\)' or 'on_finalize\\(...\\)'" }

template <class T>
struct B {
  @m void f();  // { dg-error "a metafunction run by a decorator result must return 'void' or 'std::meta::decorator_result'" }
};
B<int> b;
