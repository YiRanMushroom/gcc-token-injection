// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection" }
// This used to say ''splice_scope' not supported by
// dump_type_prefix<typeprefixerror>r'splice_scope' not supported
// by dump_type_suffix'.  Eeech.
// P3294 fork: dependent splice types are compared structurally (commit
// "c++/reflection: compare dependent splice types structurally"), so the
// two declarations have the same type and this is diagnosed as a
// redeclaration, as for 'T r{1}; T r{2};'.  Upstream says
// "conflicting declaration" / "previous declaration as".

using info = decltype(^^void);

struct S {
  int i;
};

template<info R>
void
f ()
{
  typename [:R:] r{1};  // { dg-message ".\\\[: R :\\\] r. previously declared here" }
  typename [:R:] r{2};  // { dg-error "redeclaration of .\\\[: R :\\\] r." }
}

int
main ()
{
  f<^^S>();
}
