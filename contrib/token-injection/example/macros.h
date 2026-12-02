// Native metafunctions of the example.  A translation unit that uses them
// needs only these declarations; the definitions are in the library given
// with -fnative-macro-lib=.
//
// A native metafunction is  std::meta::native_result fn (const char *):
// it gets the source text of the argument of std::meta::native_call and
// returns { true, text of the tokens } or { false, message }.  Both
// strings are NUL-terminated; the result belongs to the library and is
// copied by the compiler as soon as the function returns.
//
// The library is ordinary run-time code and need not be compiled with
// reflection (or by this compiler): there it declares a struct with the
// same two members itself.
#ifndef EXAMPLE_MACROS_H
#define EXAMPLE_MACROS_H

#if __cpp_impl_reflection
#include <meta>
using native_result = std::meta::native_result;
#else
struct native_result { bool ok; const char *text; };
#endif

// "path" -> one string literal token with the content of that file; fails
// if the file cannot be read.  extern "C": the compiler looks for the
// plain name embed_file, so this one could be written in C or built by
// another compiler.
extern "C" native_result embed_file (const char *tokens_text);

// a b c -> int get_a() const { return a; } ...   C++ linkage: found by its
// mangled name, so the library has to be built by a compiler with the
// same name mangling.
native_result make_getters (const char *tokens_text);

#endif
