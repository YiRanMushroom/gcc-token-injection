# Token injection: known issues

Problems noticed and not fixed. Each entry names the milestone in which it
was found and a way to reproduce it. All commands assume
`-std=c++26 -ftoken-injection` and `#include <meta>`.

## M1

1. **GC rooting is unreviewed.** Development ran with collection effectively
   off (`--param ggc-min-expand=10000 --param ggc-min-heapsize=8388608`).
   The token vector of a literal is a local variable of
   `cp_parser_token_sequence` and of `cxx_eval_token_seq_expr` until the
   `REFLECT_EXPR` is built, and the result of a constant evaluation is only
   as rooted as any other constexpr result. No collection point is known
   inside those functions.
   Check: run the tests in `g++.dg/token-injection` with
   `--param ggc-min-expand=0 --param ggc-min-heapsize=0`. One such pass at
   the end of M1 over all 44 tests gave no internal compiler error (it only
   looked for ICEs, not at the other diagnostics). That is not a review.

2. **`#pragma` inside a literal** is copied as pragma tokens and is neither
   rejected nor printable.
   `constexpr auto p = ^^{ a` / `#pragma omp parallel` / `b };
   consteval { __report_tokens (p); }` with `-fopenmp` prints
   `a <pragma> <pragma> b`.

3. **A macro named `id` or `tokens`** breaks the P3294R2 spellings, since
   the name after the backslash is macro-expanded.
   `#define id(x) x` then `^^{ \id("a") }`: "expected '(', 'id(' or
   'tokens(' after '\\'".

4. **Other scanners that balance brackets** do not know about token
   sequence literals; only `cp_parser_cache_group` and
   `cp_parser_cache_defarg` were taught. Error recovery
   (`cp_parser_skip_to_closing_parenthesis`,
   `cp_parser_skip_to_end_of_block_or_statement`), the lambda and
   attribute pre-scans and OpenMP clause scanning may stop in the middle of
   a literal with unbalanced parentheses. No reproducer is known that is
   not an error already.

5. **A literal with a non-constant interpolator in a non-consteval function
   is not diagnosed** when the function is never called.
   `int n; std::meta::info h () { return ^^{ \(n) }; }` compiles silently.
   `TOKEN_SEQ_EXPR` has no case in `cp_genericize_r`; whether one can reach
   the gimplifier and ICE there was not established.

6. **Mangling and modules are `sorry`**, and the `sorry` paths have no
   test. `template <std::meta::info I> struct X { void f () {} };
   void g () { X<^^{ a }> x; x.f (); }` compiled without reaching the
   mangler in a quick try. All token sequences hash alike as template
   arguments (`iterative_hash_template_arg`), which is correct but slow for
   many distinct ones.

7. **Diagnostics from `std::meta::id` / `str_lit` point into `<meta>`**, at
   the builtin call, not at the user's call (that one is in the
   "in 'constexpr' expansion of" line).
   `constexpr auto i = std::meta::id ("a+b");`

8. **`\(e)` with a class that is not string-like** gives the
   `static_assert` wording: `struct P { int a, b; }; ^^{ \(P{1, 2}) }` says
   "'struct P' has no member named 'size'" and "constexpr string must be a
   string literal or object with 'size' and 'data' members".

9. **Wide, UTF-16 and UTF-32 strings cannot be interpolated**, and a
   `char8_t` string becomes an ordinary (not `u8`) string literal token.
   `^^{ \(L"x") }` is an error; `^^{ \(u8"x") } == ^^{ "x" }`.

10. **Identifier validity in `id` is shallow**: bytes above 0x7f are
    accepted without checking that they form valid UTF-8 identifier
    characters, and names such as `__x` or `_X` are not rejected.

11. **Wide character tokens print as numbers**: `__report_tokens (^^{ L'c' })`
    prints `99`. Floating tokens print in GCC's internal form (`1.5e+0`).

12. **A literal reached during a tentative parse is captured again on each
    attempt**, interpolator operands included. Harmless today (nothing in
    the lexer buffer is modified by the capture), but each attempt
    allocates a token vector.

Status of the M1 entries after M2: 5, 7 and 8 are fixed (a literal with a
non-constant interpolator is now a call to a consteval function and is
diagnosed; diagnostics are at the user's call; the wording is "a value of
type 'P' cannot become a token"). 3 still holds with a different message
("expected '(' after '\\' in a token sequence"). 12 is no longer harmless
by construction, see 19.

## M2

13. **`tokenize` expands macros and its lexing errors are hard errors.**
    The text is pushed as a libcpp buffer after the end of the main file
    and lexed like source. `#define TWICE(x) x x` then
    `tokenize("TWICE(a)") == ^^{ a a }`. An unterminated string or a stray
    `@` in the text is an ordinary error (or pedwarn) from the lexer at the
    user's call, not a `std::meta::exception`, so it cannot be caught or
    tested with `requires`. `#` directives in the text were not tried.
    `tokenize` relies on the preprocessor being at end of file, which holds
    because the C++ front end lexes the whole translation unit before
    parsing; it would not work under `-fdirectives-only`-style streaming
    or from a PCH-reading state that was not tested.

14. **A `const char*` piece must point to the start of a string literal.**
    `id`, `str_lit`, `tokenize` take string literals, classes with
    `size()`/`data()`, characters and integers; a pointer into the middle
    of an array or to a constexpr `char` array variable is rejected.

15. **`\(nullptr)` is reported as "a value of type 'void*'"**: the operand
    reaches the builtin through an ellipsis. Promoted arithmetic types are
    recovered (`\('c')` is a `char` token), `nullptr_t` is not.

16. **`stringize` puts a space in a few places the source did not have
    one** when the neighbours could lex differently:
    `^^{ x<\(k)>::\(k) }` prints `x<1> ::1`, and two adjacent made tokens
    are separated. It never removes a space the source had. Floating tokens print in
    GCC's internal form (`1.5e+0`), which lexes back to an equal token;
    wide character tokens print as numbers and do not (M1 item 11).

17. **`stringize` of a sequence with compiler-made tokens does not round
    trip.** `\(^^int)` prints `^^int` (re-lexes as two tokens), `\(7)`
    prints `7` (re-lexes as a literal), a raw nested backslash prints `\`.

18. **Nested literals are not checked until parsed.** The interpolators of
    an inner literal are raw tokens; nothing looks at them before injection
    exists (M3). `^^{ ^^{ \(no_such_name) } }` compiles.

19. **`$name` handling rewrites lexer tokens in place.** To parse the
    identifier after `$`, the parser overwrites the value of the `$name`
    token with `name` (once per `$`-separated part) and temporarily turns
    the following token into `;`, then restores the following token. The
    `$name` token itself is left holding the last part. Tokens copied into
    the sequence are taken before that, and a literal is not re-read after
    a successful parse, but a literal reached in a tentative parse that is
    later abandoned and re-parsed sees `name` instead of `$name` for an
    identifier that had several parts (`$a$b`). No reproducer was built.

20. **`$M` where `M` is a macro, and macros named `$...`**, are expanded by
    the preprocessor before the literal exists, so `$M` interpolates the
    expansion's first identifier or fails. Same class as M1 item 3.

21. **`token_sequence` is slow by design.** Every `+=` copies the whole
    token vector, `operator[]` and each iterator dereference build a new
    one-token sequence, and each goes through a consteval call into a
    builtin. Building a sequence of n tokens one at a time is O(n²).

22. **`enum class punctuator` and the table `punctuator_tokens[]` in
    `parser.cc` must stay in the same order**; nothing checks it.

23. **`std::constexpr_print_str` and friends live in `<meta>`**, only with
    `-ftoken-injection`. P2758 puts them elsewhere. In `-fsyntax-only`
    output each message is preceded by "in 'constexpr' expansion of" lines.

24. **A non-constant interpolator operand is reported inside `<meta>`**
    ("the value of 'n' is not usable in a constant expression" at the
    builtin call in `__interp`), after a first error at the literal saying
    that the call to `std::meta::__tokens_literal` is not constant.

25. **GC rooting is still unreviewed** (M1 item 1). New in M2:
    `lex_text_into_tokens` and `cxx_eval_token_builtin` hold token vectors
    in local variables across calls into libcpp and the constant evaluator.
    One pass at the end of M2 over all 75 tests with
    `--param ggc-min-expand=0 --param ggc-min-heapsize=0` (optimized
    compiler, `-fsyntax-only`, about 21 minutes with 12 jobs) gave no
    internal compiler error and no timeout. It only looked for ICEs.

## X1

All commands here assume `-std=c++26 -ftoken-reflections` and
`#include <meta>`.

26. **Memory: the whole main token buffer is kept twice, and the copy
    lives until the end of compilation.** `-ftoken-reflections` copies every
    token of the translation unit after lexing and never frees the copy; the buffer the parser uses is still freed
    when parsing ends. Measured on a file that includes `<meta>`, `<vector>`,
    `<string>` and `<algorithm>` (`-fsyntax-only`, `-O0` compiler): peak
    RSS 104.8 MB with `-ftoken-injection`, 115.8 MB with
    `-ftoken-reflections`, no measurable difference in time (measured before the per-mem-initializer entries were added). The hash maps add one entry per
    function body, default argument, default member initializer,
    mem-initializer-list and mem-initializer in the translation unit, headers included, and
    keep those declarations alive (also `PARM_DECL`s of declarators that
    were parsed tentatively and dropped).

27. **Only tokens of the main buffer are recorded.** A function, default
    argument or initializer whose tokens the parser reads from any other
    buffer has no token reflection and the query throws. No ordinary
    declaration in this tree is parsed from another buffer (not checked
    for OpenMP). **It will matter for injected
    code**: a function defined by `queue_injection` is parsed from the
    injected sequence's buffer, so `function_body_of` on it will throw
    until the merge teaches `cp_parser_note_tokens` about such buffers
    (copy the range at that point; the injected tokens come from an
    immutable `TOKEN_SEQ`, so the copy can be taken from there). Modules and
    PCH: nothing is streamed; an imported entity throws (not tested).

28. **A defaulted parameter after a function parameter pack is not
    found in a specialization.** The parameter is looked up by position in
    the pattern, and a pack shifts positions.
    `template <class... Ts> int f(Ts... ts, int last = 42);`
    `default_argument_of(parameters_of(^^f<int, long>)[2])` throws although
    `has_default_argument` is true.

29. **A function's body is not available inside the function, and a
    member function's body not inside its class.** The range is recorded
    when the parser has finished the body; bodies of member functions
    defined in the class are parsed at the end of the outermost enclosing
    class. `struct S { void f() {} static constexpr auto b =
    function_body_of(^^f); };` is an uncaught exception.
    Same for the delegation target of item 38.

30. **`#pragma` inside a body** comes back as pragma tokens that print as
    `<pragma>` (M1 item 2). `int f() {` / `#pragma GCC diagnostic push` /
    `return 1; }`.

31. **Tokens are GCC's, not the source spelling** (as for every sequence,
    M1 "Equality"): `int f(int a = 0x10)` gives `16`; a floating literal
    prints as `5.0e-1`; `"ab" "cd"` is two tokens. Alternative tokens and
    raw strings keep their spelling.

32. **The contents of a nested token sequence literal are returned raw.**
    The body tokens of `consteval auto gen(int n) { return ^^{ int v =
    \(n); }; }` are 15 tokens including `^^`, `{`, the backslash (kind
    `unknown`), `(`, `n`, `)`. That is the same as the M2 form of a nested
    literal, so it equals `^^{ { return ^^{ int v = \(n); }; } }`. A `$name`
    inside such a body is returned as the one identifier `$name` (the copy
    is taken before the M2 `$` rewriting, item 19). Whether such a body
    parses again as intended needs injection and was not tried.

33. **A friend function defined in a class template has no token
    reflection.** `template <class T> struct F { friend T fr(F f, T t)
    { return t; } };` with a matching namespace-scope
    `template <class T> T fr(F<T>, T);` and `F<int> x;`:
    `function_body_of(^^fr<int>)` throws. The walk from a specialization to
    its pattern (`token_refl_more_general`) does not find the friend's
    definition. A friend defined in a non-template class works.

34. **`__transaction_atomic` / `__transaction_relaxed` function bodies**
    are returned whole, keyword included; never tested.

35. **Error recovery is not considered.** After a syntax error in a body
    the recorded range ends wherever the parser stopped, and the
    per-mem-initializer entries are whatever was recorded up to there.

36. **GC rooting** (see items 1 and 25): the pristine buffer and both maps
    are GC roots; `token_refl_build` holds a new token vector in a local
    until `build_token_seq_reflection`, with no allocation of anything else
    in between.
    One pass over 8 of the positive tests (`function-body`, `templates`,
    `misc`, `default-argument`, `member-initializers`, `lambdas-and-
    headers`, `default-initializer`, `default-argument-redecl`) with
    `--param ggc-min-expand=0 --param ggc-min-heapsize=0` gave no error and
    no internal compiler error. That is not a review.

37. **No test of `-ftoken-reflections` together with injection**, because
    this tree has none. The two exit examples of the milestone (logging
    wrapper, moving initializers to another class) build the token
    sequence of the new declaration and check its text
    (`exit-logging-wrapper.C`, `exit-move-initializers.C`); they do not
    compile the result.

38. **Delegating constructor: the target is only known after the
    delegating constructor's definition has been processed.**
    `member_initializers_of(body)[0].first` is the target constructor for a
    non-template class once the constructor's body has been parsed. For
    `template <class T> struct Box { Box(); Box(int) : Box() {} };` it is
    `^^Box<long>` (the class) as long as `Box<long>::Box(int)` has not been
    instantiated, and the target constructor afterwards; so the answer
    changes during the translation unit. A constructor template queried as
    a template always gives the class. The target is taken from the
    initialization `perform_target_ctor` built (first call to a constructor
    of the class); a delegation whose initialization contains no such call
    (never seen) gives the class.

39. **`member_initializers_of`: dependent bases and pack expansions are
    substituted at the query, with the class's template arguments only.**
    A mem-initializer-id that depends on a template parameter of a
    constructor template (not of the class) is substituted with the wrong
    or incomplete arguments when the constructor template is asked as a
    template; not tested. For a constructor template of a partial
    specialization asked as a template the class's arguments (those of the
    primary template) are used, which is wrong; a non-template constructor
    of a partial specialization is right (tested). If the substitution
    fails the entry is the null reflection plus the whole mem-initializer.
    That null form is otherwise only for constructors of a dependent
    class, which no test reaches.

40. **A function-body reflection is hidden from other metafunctions by
    replacing its handle, per argument.** Only direct `info` arguments are
    covered. A body reflection inside a range of `info` (`substitute`,
    `can_substitute`, `reflect_invoke`-like arguments) is not neutralized
    and is then treated as a reflection of a strange kind by code that
    looks at the handle only; not tested. `identifier_of` and `parent_of` throw;
    `source_location_of` returns a default location and `can_substitute`
    with a body in the argument range returns without an exception.

41. **Mangling of a body reflection as a template argument** is `fb`
    followed by the function's encoding; not demangled by anything, and
    for the body of a function template it is the same as for the
    template's pattern declaration. Only exercised by one variable template
    in `function-body.C`.

42. **Class definitions: what `member_specification_tokens_of` does not
    give.** No class name, `final` or class attributes; the base-clause
    and the class-key are separate (`base_clause_tokens_of`, item 46;
    `class_key_of`, item 47). The tokens
    are the member-specification as written, so access defaults are
    implicit: the members of a `class` copied into a `struct` change
    access unless the caller uses `class_key_of`. Names are not qualified or resolved (`T`, a typedef of the
    enclosing class, a macro-expanded name). Items 30-32 apply (pragmas,
    GCC spellings, nested token sequence literals).

43. **`class_definition_of` instantiates the class** (`complete_type`)
    when the argument is a specialization, and errors of that
    instantiation are hard errors, not exceptions. A specialization asked
    before a later, better matching partial specialization is declared is
    ill-formed in C++ anyway; here it silently keeps the earlier choice.

44. **Not available for**: enums (out of scope), closure types, classes
    completed by `define_aggregate`, classes that will come from injected
    code (item 27), a class from inside its own definition (default member
    initializers and static member initializers are inside; member
    function bodies are parsed after the closing brace, not tested).
    Type-only queries such as `is_class_type(def)` throw rather than
    return false. Local classes of function
    templates and member classes of partial specializations were not
    tested.

45. **Mangling** of a class-definition reflection as a template argument
    is `cd` + the type's mangling (project invention; one variable
    template in `class-definition.C` uses it).

46. **`base_clause_tokens_of` returns the pattern's tokens for a
    specialization.** `template <class T, class... Bs> struct Tmpl :
    Mixin<T>, Bs... {};` gives `Mixin<T>, Bs...` for `Tmpl<int, A, B>`;
    pasted into a non-template class it does not compile. Names are not
    qualified (a base found by lookup in the enclosing class or namespace
    of the original may not be found where the tokens are used). The
    range is recorded even for a class-head whose class is then not
    defined because of an error. Not tested: a local class of a function
    template, a member class of a partial specialization, `decltype` /
    splice base-specifiers.

47. **`class_key_of` is derived, not recorded.** It reads
    `CLASSTYPE_DECLARED_CLASS` / `UNION_TYPE` of the type whose definition
    was found. A union cannot be a specialization of a non-union template
    (GCC rejects it), so the union case is only tested for plain and
    nested unions. The enumerators are `class_`, `struct_`, `union_`
    (0, 1, 2); the names are this project's. Not tested: local classes of
    function templates, member classes of partial specializations.
