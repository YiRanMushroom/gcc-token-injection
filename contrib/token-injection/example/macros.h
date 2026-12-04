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

// The structured interface (token_injection_native.h): the function gets
// its argument as a token sequence handle, entity tokens included, asks
// the compiler about reflections through a table of C functions and
// returns a sequence that may contain entity tokens.  The compiler sees
// from this declaration which interface a function uses.
#include "token_injection_native.h"

// \(^^C) -> for each non-static data member m of the class C:
//   <type of m> const& get_m() const { return m; }
//   void set_m(<type of m> const& v) { m = v; }
// where <type of m> is an entity token (not text), so it names the type
// whatever its scope.  Written against the C table directly.
extern "C" tin_result make_accessors (const tin_api *api, tin_seq args,
				      tin_seq *result);

// \(^^C) -> static constexpr const char *field_names[] = { ... };
//           static constexpr int field_count = N;
//           template<class F> void for_each_field(F f) { f("m", this->m); ... }
// (the member in this->m is an entity token).  Written with the typed
// C++ layer (token_injection_native.hpp); C++ linkage.  Fails with the
// message "reflection 'int' is not a class type" for \(^^int).
tin_result describe_fields (const tin_api *api, tin_seq args,
			    tin_seq *result);

// Error paths, used by the tests: needs_v99 requires version 99 of the
// table; bad_handle passes a handle that does not exist.
extern "C" tin_result needs_v99 (const tin_api *, tin_seq, tin_seq *);
extern "C" tin_result bad_handle (const tin_api *, tin_seq, tin_seq *);

// Version 2 of the table.
// \(^^C) \(^^S) \(^^E) \(^^D) -> constexpr facts computed with gtl::native::invoke
// (see v2.cpp).
tin_result v2_facts (const tin_api *, tin_seq, tin_seq *);
// a b c -> a warning at a, an error at b, a note at c.
extern "C" tin_result report_second (const tin_api *, tin_seq, tin_seq *);
// "path" -> the file's content as a string literal; the file is a
// dependency of the translation unit (-MD).
tin_result read_text (const tin_api *, tin_seq, tin_seq *);

// Version 3 of the table.
// \(^^lib::square) \(^^lib::twice) -> constexpr facts computed with
// invoke by reflection (gtl::native::invoke (info, ...), gtl::native::extract; see
// v3.cpp).
tin_result v3_facts (const tin_api *, tin_seq, tin_seq *);
// \(s) for a geo3::shape s (wire.hpp) -> facts about wire round trips
// (see wire.cpp).
tin_result wire_facts (const tin_api *, tin_seq, tin_seq *);

#endif
