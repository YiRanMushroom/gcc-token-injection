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
