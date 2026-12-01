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
    exists (M3). `^^{ ^^{ \(no_such_name) } }` compiles. Since the merge
    with M3 the error comes when the outer sequence is injected and the
    inner literal is parsed (`inject-nested-literal.C`).

19. **`$name` handling rewrites lexer tokens in place.** To parse the
    identifier after `$`, the parser overwrites the value of the `$name`
    token with `name` (once per `$`-separated part) and temporarily turns
    the following token into `;`, then restores the following token. The
    `$name` token itself is left holding the last part. Tokens copied into
    the sequence are taken before that, and a literal is not re-read after
    a successful parse, but a literal reached in a tentative parse that is
    later abandoned and re-parsed sees `name` instead of `$name` for an
    identifier that had several parts (`$a$b`). No reproducer was built.
    After the merge with M3: a literal inside injected tokens is parsed
    from the injection's private copy, so the rewriting never touches the
    tokens of a `token_sequence` value; `$a$b` in an injected
    expression-statement (tentative parse as a declaration first) is in
    `inject-nested-literal.C` and works.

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

## M3

26. **A consteval block in a template cannot inject**: done in M6 (see
    "M6: templates" below for what remains).

27. **A type token is a `decltype`.** `\(^^int)` is parsed as a
    `CPP_DECLTYPE` token. Visible effects:
    - diagnostics name `decltype`: `^^{ unsigned \(^^int) u; }` gives
      "'unsigned' specified with 'decltype'";
    - no out-of-class destructor name: `^^{ \(^^Q)::~\(^^Q) () { } }` is
      "expected class-name before 'decltype'";
    - a constructor or destructor can be named only by the token of the
      class being defined, in a class-scope injection (there the token is
      turned into the class name); an out-of-class definition
      `^^{ \(^^Q)::\(^^Q) () { } }` does not work;
    - `struct \(T)`, `enum \(T)` and `typename \(T)` work because the
      keyword is dropped when the copy is made, so a sequence that puts a
      class-key before a type token for another purpose
      (`^^{ struct \(^^C) { int i; }; }`) gets whatever `decltype` gives
      there, not a redefinition error;
    - the token for the class being defined is the plain class name, which a
      local variable or parameter of the same name in an injected member
      function body hides.

28. **A class template token cannot be a template template argument.**
    `^^{ UsesTT<\(^^Box)> x; }` becomes `UsesTT<[: r :]>`, which this GCC
    rejects ("cannot use template 'Box' in a splice expression"); the
    hand-written `UsesTT<[: ^^Box :]>`, `template [: ^^Box :]` and
    `typename [: ^^Box :]` are rejected too.

29. **The keyword put before a template token is a guess from the tokens.**
    `typename` or `template` is chosen from the kind of template and from
    whether a balanced `< ... >` followed by `::` comes next, counting
    `()[]{}` and treating `>>` as two closers. An argument list containing
    an unparenthesised `>` or `<` operator (`\(tmpl)<(a > b)>::x` is fine,
    `\(tmpl)<a < b>::x` is not) picks the wrong keyword. A class template
    token not followed by `<` is a bare `[: r :]`; class template argument
    deduction with it happened to work in a declaration statement
    (`^^{ \(^^Box) b{1}; }`), other positions were not tried.

30. **`queue_injection` from a nested constant evaluation inside the block
    is rejected**, because that evaluation has its own
    `constexpr_global_ctx`.
    `consteval { constexpr int z = (queue_injection (^^{ int k; }), 0); }`
    gives "'queue_injection' not evaluated from 'consteval' block".
    `define_aggregate` behaves the same way.

31. **The injection site is found by the name of the caller.** The note
    points at the call of a function named `queue_injection` if the builtin
    is called from one (the `<meta>` wrappers), otherwise at the builtin
    call. A user function named `queue_injection` that calls the builtin
    moves the site to its caller.

32. **The note is printed for every diagnostic** issued while an injection
    is being parsed, warnings and notes included, also when the diagnostic
    is about something the injected tokens only triggered (a template
    instantiation). It is printed by the C++ text starter only: SARIF and
    JSON output do not have it. The wording is the same for all levels; the
    consteval block itself is not shown.

33. **Injected buffers are never freed and are searched linearly.** Each
    injection adds a token vector to `injected_buffers`;
    `cp_parser_push_lexer_for_tokens` scans all of them, newest first, for
    every pushed lexer (every late-parsed member function body, default
    argument, ...). A translation unit with tens of thousands of injections
    will feel it.

34. *Fixed by the merge with M2.* Errors from `std::meta::id` tokens were
    located in `<meta>` (M1 item 7); they are at the `id` call now, as
    P4380R1 §2.11 wants, and `inject-diag-location.C` expects that.

35. **Adjacent string tokens are joined when injected tokens are parsed**,
    also when they come from different sequences, where the paper says
    they must not be (it concatenates before capture only). Decided to stay
    that way, reasons in `IMPLEMENTATION_NOTES.md`, "After the merge with
    M2"; `inject-string-no-concat.C` asserts it. Not an `xfail` any more.

36. **Only `members_of` works on a class being defined.** The other
    member queries (`nonstatic_data_members_of`, `bases_of`, ...) still
    throw for an incomplete class. A defaulted comparison operator that is
    not yet known to be deleted is returned without being synthesized, and
    the implicitly declared special members are absent.

37. **Injected `#pragma` tokens** (M1 item 2) reach the parser. In a
    namespace injection the parser is not `the_parser`, which the pragma
    code uses. Not tried.

38. **Unreachable error.** "unexpected token in injected token sequence"
    (tokens left after the nested loop) needs a stray `}` or similar, which
    a literal cannot contain; no test reaches it.

39. **Namespace injection from a class body and unparsed queues.** The
    namespace form uses a new parser, so a class it defines is completed at
    once. Entities it declares are visible to the rest of the open class,
    but the open class is still incomplete inside the injected
    declarations (as it would be for a friend defined in place).

40. **Garbage collection under a namespace-scope injection is switched
    off, not understood.** One pass of the 44 `inject-*.C` tests with
    `--param ggc-min-expand=0 --param ggc-min-heapsize=0` found two
    crashes; both are gone, no test crashes now. The first was a type token
    without `tree_check_p` (fixed). The second: a function definition
    injected at namespace scope by the one-argument form
    (`namespace L { consteval { queue_injection (^^{ int f () { return 1; } }); } }`)
    ran a collection from `expand_or_defer_fn` while
    `cp_parser_consteval_block` was still on the stack, and a later
    collection crashed marking a freed `TYPE_ARG_TYPES` list of a member
    function type. `cp_parser_drain_injections` now raises
    `function_depth` around the nested declaration loop, so nothing is
    collected until the next top-level function after the block; the tree
    that was not rooted was not identified. The pass was run once, on the
    M3 tests only, and the 43 other tests were not run again after the
    second change.

## Merge of M3 with M2

M3 was written on M1 and numbered its items 1 to 15; they are 26 to 40
above.

41. **No GC stress pass after the merge.** The passes of items 25 and 40
    were each run on one branch. The merged compiler was only run on the
    121 tests with default GC parameters.

42. **Interpolating a `constexpr` local without a capture works only
    outside templates.** `\(x)` / `$x` / `${x}` where the operand is
    exactly the name of a constexpr variable of an enclosing function is
    replaced by the variable's value (`token_interpolator_constant_operand`),
    because `std::meta::__interp` takes its operand by reference and a
    consteval block is a captureless lambda. Not done when
    `processing_template_decl` (a lambda in a function template:
    "'piece' is not captured"), nor for a larger expression that binds a
    reference to a class-type local (`\(piece + piece)`, `\id(nm)` with a
    `string_view nm`: same error), nor for pack patterns. `\tokens(x)` and
    scalars in larger expressions (`\(n + 1)`) need nothing, by the
    ordinary rules.

43. **A value token is not a literal token.** It parses as a finished
    primary-expression, so `\(5)_x` is not a user-defined literal
    ("expected ',' or ';' before '_x'"). String values are real string
    tokens: `extern \("C"sv) { }`, `operator \(""sv) _x` and
    `static_assert(c, \("msg"sv))` work.

44. **An entity token between the braces of a nested literal is rewritten
    with the rest of the injected sequence** (to `decltype`, `[: r :]`,
    ...) before the nested literal captures it. A literal cannot produce
    that (its nested literals are copied raw); `+` or `tokenize` with
    unbalanced braces can. Tried with a type only: the inner sequence
    gets one `decltype` token, which still means the type.

45. **`queue_injection(token)` does not compile**; write
    `queue_injection(token_sequence{t})`. The paper has only the
    `token_sequence` overloads and `token` has no implicit conversion here.


## M4 and M5: macros, `immediate_injection`, helpers

46. **A macro call cannot stand where a type, a base-specifier or a
    declarator is expected.** Only statement, declaration (whole
    declarations) and expression positions. `id!(int) y = 3;`,
    `struct D : id!(B) { }`, `void f(id!(int) a)`, `H<id!(int)>` are
    errors (in a template argument or parameter the call is tried as an
    expression). Mem-initializer lists and enumerator lists likewise.

47. **The macro name cannot be a template-id or have one in its
    qualifier**: `dep<T>!(x)` and `H<int>::m!(3)` are not recognised
    (recognition is `[::] id (:: id)* !` on raw tokens). A function
    template whose arguments are deduced from the two token sequences
    works.

48. **Statement or expression at the start of a statement is decided by
    one token** after the closing bracket (IMPLEMENTATION_NOTES M4,
    decision 7). `m!(a) + 1;` and `m!(a) * b;` are parsed as a statement
    macro followed by `+ 1;` / `* b;`, here an error ("expected ';' at end of input").

49. **Expression-position expansion is as if parenthesised**, which the
    drafts did not assume: `decltype(id!(x))` is `int&`, an expansion
    cannot supply two function arguments, and an expansion cannot be a
    partial expression (`a +`). No way to opt out.

50. **`immediate_injection` in a template**: done in M6.

51. **`immediate_injection` is not transactional.** When the tokens fail
    to parse, what was declared before the error stays, and the block goes
    on being evaluated.

52. **A splice in a `consteval` block cannot name what the same block
    injects** (operand evaluated at parse of the block). Reflection
    queries at evaluation time work.

53. **Calls taking token sequences are never memoized** by the constexpr
    cache (correct locations bought with compile time). Not measured.

54. **`macro_expansion_context` in a template** is the template pattern's
    scope (the function or class template being parsed), not an
    instantiation: expansion happens at parse.

55. **`split_commas` is a library loop over a compiler builtin**: one
    builtin call per piece, each rescanning from its start position.
    Linear per piece, fine for argument lists.

56. **`source_text_of` falls back to `stringize` silently** when the
    tokens are not one piece of source (preprocessor macro in the
    argument, concatenation). The caller cannot tell which it got.

57. **Only `std::source_location` among class types becomes a value
    token**; this was added for the assertion macro and is not a general
    rule for structural class values.

58. **A label at the end of a statement-position expansion** (`m!(again:)
    ++n;`) is an error: the expansion is parsed as complete statements.

59. **Negative tests are blessed, not designed**: their `dg-error` lines
    record what the compiler says now, with absolute line numbers at the
    end of each file. Some follow-on errors are poor (for example after a
    mismatched bracket in a macro argument, the rest of the line is
    swallowed up to the bracket that balances).

60. **The macro-or-not decision ignores the name's meaning until the
    lookup**: with `-fproc-macro`, `x !(y)` where `x` is a variable is now
    the error "'x' is not a macro" (it was never valid C++ in statement
    or expression start, but the message is new).

## M6: templates

61. **Packs are not visible by name in tokens injected at instantiation.**
    A template parameter pack (`sizeof...(Ts)`, `Ts...`) is "not
    declared"; a function parameter pack (`ts`) likewise (GCC names the
    instantiated parameters `ts#0`, ...). Everything else is bound by
    name. Work around by interpolating: build the tokens from reflections
    or values in the block (`template-tuple.C` does). Binding packs needs
    the spike's "retemplate" scheme (parse as a template, substitute at
    once), which costs `typename`/`template` in the tokens.
    Test: `template-neg.C`.

62. **Injected members are checked eagerly**: changed (M6 follow-up).
    The body of a member function injected into a class template
    specialization is parsed when the function is first needed. Still
    parsed when the class is instantiated: default arguments,
    noexcept-specifiers, default member initializers; the bodies of
    injected member function *templates* (as template definitions, so
    only their non-dependent parts are checked); friend function
    definitions; everything in a local class of a function template.
    Differences from a member written in the template:
    - a `constexpr` injected member is parsed at its first use of any
      kind, also in an unevaluated operand;
    - the body is parsed at the first odr-use, not at the end of the
      translation unit, so it sees the declarations visible there (the
      enclosing namespace as it is at that moment);
    - the tokens are still parsed once per specialization that needs
      them; nothing is shared between specializations;
    - a body that is never needed is never parsed, so a syntax error in
      it is not reported (a template member is at least parsed once).
    Tests: `template-lazy-bodies.C`, `template-lazy-bodies-neg.C`.

63. **Never a substitution failure.** Errors in injected tokens are hard
    errors, also when the instantiation was triggered from a SFINAE
    context or a requires-expression (the parser has no `complain`).

64. **The template's own code cannot name what a block injects**, in
    class and function templates alike (two-phase lookup; P4380R1 §2.1
    notes the problem and leaves it). Inject the using code as well.
    Declarations injected into a function body are visible to later
    injected tokens of the same block scope only.
    Tests: `template-template-late-name-lookup.C`,
    `template-function-template-nondependent-block.C`.

65. **`break`, `continue`, `case` in statements injected at instantiation**:
    fixed (M6 follow-up). The loop and switch context of the block is
    recorded when the template is parsed. Test: `template-loop-context.C`.

66. **Where lookup happens is GCC's point of instantiation.** For function
    templates usually the end of the translation unit: later declarations
    are found, and `queue_injection(ns, ...)` from a function template
    body takes effect only then (a `static_assert` right after the first
    use does not see it). `constexpr` functions needed in a constant
    expression are instantiated earlier. Same program, different result
    depending on how the function is first used.

67. **Parameter names are bound, not hygienic.** Any `T` in the tokens
    that is not a member of the class means the template argument, also in
    tokens made by a library function that meant some other `T`. A
    non-type parameter is bound as a constant of the argument's value (a
    prvalue; for a class-type parameter the template parameter object's
    identity is lost).

68. **An access specifier in injected tokens**: fixed (M6 follow-up). It
    lasts until the next access-specifier written in the template, as
    outside templates. Not covered: a member enumeration of the pattern
    that follows keeps its written access. Each access-specifier written
    in a class template now adds an entry to `CLASSTYPE_DECL_LIST` (with
    `-ftoken-injection` only); module streaming of such a class was not
    tried. Test: `template-access-specifier.C`.

69. **Not tested**: modules and PCH; `#pragma` in the tokens (segfaulted
    in the spike); blocks in local classes of function templates; friend
    declarations and deduction guides in injected tokens; a generic lambda
    whose block names an enclosing local it captures only implicitly (the
    spike found that impossible); explicit instantiation definitions were
    only compiled, not linked across translation units; unions; constraint
    checking order when an injected member is needed while the class is
    still being instantiated.

70. **A block that depends on no template parameter is still evaluated
    for every instantiation** (the user decided the semantics stay; a
    cache of the queued sequences was considered and not built). GCC has
    no "non-dependent" notion for these blocks: the block is a lambda
    written in a template, so its closure type and call are dependent by
    construction, and deciding independence means walking the lambda body
    for uses of template parameters and of enclosing declarations. On top
    of that the evaluation itself would have to report that it made no
    reflection query whose answer depends on the specialization
    (`members_of(^^S)`, `access_context::current()`,
    `macro_expansion_context`, `define_aggregate`, ...), which needs a
    flag set at every such query in `reflect.cc`, and `immediate_injection`
    could not be cached at all because it parses during the evaluation.
    That is a new analysis plus an audit of the metafunctions, not a small
    change, and the saving is only the constant evaluation: the tokens
    are parsed per instantiation either way.
