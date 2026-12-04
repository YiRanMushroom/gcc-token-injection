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

6. **Mangling is `sorry`**, and the `sorry` path has no test (modules:
   fixed, streamed since "Token sequences and macro state in modules"). `template <std::meta::info I> struct X { void f () {} };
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

16. **`display_string_of` puts a space in a few places the source did not have
    one** when the neighbours could lex differently:
    `^^{ x<\(k)>::\(k) }` prints `x<1> ::1`, and two adjacent made tokens
    are separated. It never removes a space the source had. Floating tokens print in
    GCC's internal form (`1.5e+0`), which lexes back to an equal token;
    wide character tokens print as numbers and do not (M1 item 11).

17. **`display_string_of` of a sequence with compiler-made tokens does not round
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

42. **Fixed 2026-12-04 for templates** (the operand is finished again at
    instantiation, `cp_finish_interpolator_operand`); what follows is the
    old text. **Interpolating a `constexpr` local without a capture works only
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

43. *(2026-12-04: `\(5)` is an error now; value tokens come only from
    `std::meta::wire_token` and the native interface.)* **A value token is not a literal token.** It parses as a finished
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

47. **(Partly superseded, round 3: a dependent class qualifier `P::m!()`
    works.)** **The macro name cannot be a template-id or have one in its
    qualifier**: `dep<T>!(x)` and `H<int>::m!(3)` are not recognised
    (recognition is `[::] id (:: id)* !` on raw tokens). A function
    template whose arguments are deduced from the two token sequences
    works.

48. **Statement or expression at the start of a statement is decided by
    one token** after the closing bracket (IMPLEMENTATION_NOTES M4,
    decision 7). `m!(a) + 1;` and `m!(a) * b;` are parsed as a statement
    macro followed by `+ 1;` / `* b;`, here an error ("expected ';' at end of input").

49. **Expression-position expansion is as if parenthesised**: fixed.
    Expansions are spliced (round 2026-12-02 b); the `decltype` part
    (`decltype(id!(x))` was `int&`) is fixed in round 2026-12-02 d: the
    operand of `decltype` is what the spliced tokens are, also for a call
    that waits for an instantiation.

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

56. **`source_text_of` falls back silently**: fixed (user decision
    2026-12-02). It throws `std::meta::exception` when the tokens are not
    one piece of source text; see items 194 to 196.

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


## M7: receiver form

61. **A second copy of the main token buffer** is kept for the whole
    compilation under `-fproc-macro` (and one of every injected buffer),
    never freed. Not measured; X1 (`-ftoken-reflections`, item 140)
    reports about 11 MB for a small TU and reuses this copy when both
    flags are given.

62. **Receiver form in statement position: what the scan gives up on.**
    `cp_parser_receiver_macro_in_place` does not look when the statement
    starts with a keyword other than `this`, and stops at a `{` outside
    brackets. So `static_cast<T&>(x).m!(1);`, `int(x).m!();`,
    `S{}.m!();` and `[]{ ... }().m!();` at the start of a statement are in
    expression position: fine if the expansion is one expression, an
    error if it is a statement (`do { } while (false)`). Write
    `(S{}).m!();`.

63. **Statement or expression is decided by one token** after the closing
    bracket, as in M4 (item 48): `x.m!() + 1;` and `x.m!() * y;` are a
    statement macro followed by `+ 1;`.

64. **The leading postfix-expression of a statement that contains a
    receiver call is parsed twice** when the statement turns out not to be
    a statement macro (tentatively to look for the receiver, then again as
    an ordinary statement); semantic errors in it (`undeclared.x +
    y.m!();`) can be reported twice. Not tried.

65. **No receiver form in member-declaration position** (`x.m!(...);`
    directly in a class body) and none in the positions M4 lacks (item
    46).

66. **A receiver from injected tokens can contain rewritten entity
    tokens**: the pristine copy of an injected buffer is taken after
    `cp_materialize_injection` turned reflection tokens into `decltype`
    tokens or `[: r :]`. They still mean the same entity (compare item
    44); `display_string_of` of such a receiver prints the rewritten form. Not
    tried.

67. **`macro_receiver_is_arrow()` is not confirmed by the user.** A macro
    function called directly (`m(^^{p}, ^^{})`) from another macro's body
    sees the answer of the enclosing macro call.

## M8: expression macros

68. **No fallback between macro kinds.** Once lookup finds an annotated
    declaration, `name!(...)` is an expression macro call: arguments that
    are not expressions and "no viable declaration" are errors even if a
    raw-token function of that name exists (IMPLEMENTATION_NOTES.md M8,
    decision 1, open).
69. **Expression macros only where an expression is parsed.** At the start
    of a statement the call is parsed as an expression-statement (fine);
    in declaration or member-declaration position (`f!(x);` at namespace
    or class scope) a type-dependent call is a `sorry`, a non-dependent
    one is expanded as declarations like an M4 macro.
70. **The selection parse is real.** Arguments (and operator operands) are
    parsed once to select and again inside the expansion: a lambda in an
    argument creates two closure types, templates are instantiated by the
    discarded parse, "unused" warnings can differ. Inside templates the
    first parse is an evaluated context.
71. **Type-dependent calls: names are looked up at instantiation only.**
    The tokens are not parsed at definition time, so there is no
    two-phase lookup: non-dependent names in the expansion (and in the
    argument tokens the impl pastes) are looked up at the point of
    instantiation, in the instantiation's scope plus the bound template
    parameter names. Declarations that appeared after the template are
    found.
72. **Function parameter packs in the pasted tokens do not work** in a
    type-dependent call: `count!(ts...)` selects correctly, but the tokens
    `ts ...` parsed at instantiation say "'ts' was not declared" (the pack
    has been expanded into `ts#0`, `ts#1`). Template parameter packs named
    in the tokens are bound and work.
73. **Not SFINAE-friendly.** An expression macro call in a
    requires-expression, a trailing return type or a default template
    argument is expanded with hard errors; a failing selection or
    expansion at instantiation is an error, not a substitution failure.
74. **A `MACRO_EXPR_CALL` copied by the compiler** (default arguments or
    NSDMIs of templates re-parsed per instantiation are fine; trees that
    are `copy_node`d before substitution keep working because the table
    index is in the node). The operator form's side table is keyed by the
    node instead: a type-dependent operator expression whose node was
    copied before `tsubst_expr` sees it is not found, and an annotated
    operator selected there gives the "selected by a call, by a rewritten
    candidate, or by an operator expression for which the operator form
    is not implemented" error. Not observed in the tests.
75. **Operator form: what expands.** Binary operators, compound
    assignment and `=`, prefix unary operators including `*`, `&`, `++`,
    `--`, postfix `++`/`--`, subscript; since 2026-12-02 also the comma
    operator, `operator()` on an object, and each step of a fold
    expression. NOT: `operator->`,
    `->*` via the member-pointer path, operators
    reached through range-for desugaring, `new` /
    `delete`, conversion functions, literal operators, rewritten
    candidates (`!=` from `==`, reversed, `<=>`), and the call spelling
    `operator+(a, b)` (also no `operator+!(a, b)`). All of these give the
    error quoted in 74 when an annotated operator is selected.
76. **Operator form under tentative parsing.** The expansion runs every
    time the operator expression is parsed; a tentative parse that is
    later abandoned has already evaluated the impl once (impls have no
    side effects to speak of, but its diagnostics follow the tentative
    rules of the surrounding parse). The call form uses the tentative
    firewall and is not affected.
77. **`macro_expr_op_slot` is a global.** It is saved and restored around
    every armed build, but an instantiation triggered from inside an
    armed `build_new_op` that reaches an operator expression through a
    path that does not arm or clear the slot would hand its annotated
    operator to the outer expression. Not observed.  (The comma operator
    and fold steps arm the slot since 2026-12-02; the call operator arms
    it around the whole `finish_call_expr`, argument conversions
    included.)
78. **`a < b > !(c)`**: fixed 2026-12-01 for an unqualified name that
    lookup finds as a variable, parameter, data member or enumerator
    (then it is the comparison). Still taken for a template-id macro
    call by shape alone: a qualified name (`ns::a < b > !(c)`), a name
    after `.` or `->` (`s.a < b > !(c)` with a data member `a`), and a
    name that lookup does not find. Write `(a < b) > !(c)` there.
79. **Template arguments on a raw-token macro** (`xs.map<int>!{...}`) are
    sent down the expression macro path and fail there with whatever
    that path says ("expected '(' after template-argument-list", "not an
    expression macro"); there is no dedicated diagnostic.
80. **Splice template arguments** (`to<[:r:]>` with r a class template):
    added only for non-dependent splices; a dependent `[:r:]` naming a
    template in a template argument list is still parsed as an
    expression.
81. **Receiver chains**: fixed 2026-12-01 by the parse cache; the cost
    is linear in the number of stages as long as each stage pastes its
    receiver whole (IMPLEMENTATION_NOTES.md, round 2026-12-01 b). A
    stage that takes the receiver apart, puts it after `.`/`->`/`::`,
    or uses it only inside a lambda parses it again, and a chain of
    such stages is exponential as before.
82. **Comment drift in `parser.cc`**: the block comment in front of
    `cp_parser_macro_call` now stands in front of the M8 helpers inserted
    before the function.
83. **`obj.template name!(...)` on a raw-token macro** is accepted (the
    keyword is skipped) since the template-id work; M7 rejected it.

## Follow-up 2026-12-01: member first, qualified names, sequence variables

84. Resolved 2026-12-02: with a type-dependent receiver the lookup and the
    expansion of `t.name!(...)` wait for the instantiation, in expression
    and in statement position (IMPLEMENTATION_NOTES.md, round 2026-12-02).
85. Resolved 2026-12-02: a static member raw-token macro is called as
    `c.m!(...)` with the object as the receiver.
86. **Statement-position scan and qualified names**: only `::`opt
    (namespace `::`)* name is recognised by the token scan; if an earlier
    tentative parse has already turned the qualifier into one
    nested-name-specifier token, or the qualifier is `decltype(...)::` or
    a template-id, `x.ns::set!(1);` is not a statement macro (it is then
    parsed as an expression, where a raw-token macro that expands to
    statements fails).
87. **`obj.ns::name!(...)` with an annotated function does no ADL** and
    members are not considered at all, by design; `obj.Base::name!(...)`
    never reaches a raw-token macro.
88. **Token sequence variable in an expression is one expression, not
    token pasting** (`two! * 3` with `^^{ 1 + 1 }` is 6; `1 op!` is an
    error). In statement position `two! * 3;` is the statement `(1 + 1)`
    followed by `* 3;` because `*` may start an operand (M7's list); write
    `(two! * 3);`.
89. **Token sequence variables in templates**: a value or type that
    depends on a template parameter is an error at `name!`, not an
    expansion at instantiation.
90. **Not token sequence variables**: variable template specializations
    (`v<int>!`), non-static data members, parenthesised or computed
    operands (`(seq_expr)!`, `f()!`). A local variable named like a
    macro hides the macro for `name!(...)`, as any declaration does.
91. **`name!` lookup cost and side effects**: every `name !` shape at the
    start of an operand, statement or declaration does one ordinary
    lookup of the (possibly qualified) name with the tokens saved and
    rolled back; an undeclared qualifier in such a place is diagnosed by
    that lookup first.
92. **Call through an expanded name has no ADL**: `callee!(x)` with
    `callee = ^^{ f }` resolves `f` inside the expansion by ordinary
    lookup only.

## Round 2026-12-01 b: parse cache, operator operands

93. **A macro operand pasted whole is one parsed operand** (intended):
    `\(args) * 2` with the argument `1 + 2` is 6, at every place where
    the operand's tokens stand whole. The first such place uses the
    expression parsed at the call, so names in it are those at the call
    even if the expansion declares the same name around it; the second
    and later places, and a place inside a lambda or other function,
    `sizeof` or `noexcept` in the expansion, parse the tokens again
    where they stand (one operand, but names are looked up there).
    Plain text pasting remains for: a one-token operand, a place after
    `.`/`->`/`::`/`^^`, before `::` or as the operand of `decltype( )`,
    an operand that is an overload set, a braced list or a pack
    expansion, several subscript indices, a dependent call with a pack
    among the arguments, and all arguments of raw-token macros.
94. **The first parse of an expression macro's arguments is an ordinary
    evaluated parse** and is not undone when the expansion does not use
    the argument (or uses it only in a place where the cache does not
    apply): lambdas in the argument get a closure type that is never
    used, templates are instantiated, an enclosing lambda captures what
    the argument names, variables count as used. Before, the parse was
    unevaluated outside templates.
95. **The cache identifies an operand by its tokens**: a run of the same
    tokens in the same order in the expansion is the operand, however
    the macro produced it (pasted whole, or rebuilt token by token).
    A macro cannot ask for "text only".
96. **Operator form**: an implementation shared by prefix and postfix
    `++`/`--` cannot tell which was written (both get the operand as
    receiver and empty args); declare them with different
    implementations. For `a[i, j]` args is `i , j`.
97. **Token sequence stores**: a sequence made by `+=` shares storage
    with the sequence it was made from; reading the older value later
    (`t = s; s += x; ... t ...`) copies it once. Appending alternately
    to two sequences that started from the same value (`a = s + x;
    b = s + y;` in a loop on `s`) is still quadratic. `x + s` (prepend)
    and a literal that has the sequence in the middle copy as before.
98. **ICE on long one-line text lexed at compile time** (found by the
    complexity audit, not new): `source_text_of(s)` on a sequence whose
    source text is one line of several hundred tokens (seen from about
    800 columns), and likely `tokenize` of such a string, dies in
    `linemap_add` (libcpp/line-map.cc:586) under `lex_text_into_tokens`:
    the pushed buffer needs a wider column range than the current line
    map has. The same tokens spread over lines of normal length work.
99. **Macro calls nested in macro arguments are quadratic in the nesting
    depth** (`m!(m!(m!(...)))`): each level's arguments are all the
    tokens of the levels inside it and are copied and parsed again by
    that level's expansion. Depth 500 / 2000 / 8000 costs about 0.4 /
    1.6 / 14 s above the baseline with the -O0 compiler. Inherent to
    raw-token arguments; not changed.
100. **Token sequence values hash by their length and first eight
    tokens** for the constant evaluator's cache of calls: a consteval
    function called with very many sequences that agree in those (same
    length, same first eight kinds and identifiers) degrades to a
    linear search per call.

## Round 2026-12-02: macros only after a dot, deferral with a dependent receiver

101. **Resolved (round 2026-12-02 b, rest-of-block deferral).** Was: a
    deferred statement macro could not declare names for the rest of the
    template (`t.decl!(k); return k;`). Now the statement and the rest of
    the block are parsed at instantiation (`defer-block-1.C`).
102. **Resolved (round 2026-12-02 b, splicing).** Was: a macro call was one
    expression or one run of whole statements. This held everywhere, not
    only for deferred calls: partial expansions such as `t.ty!() x = 3;`
    or `return t.half!() 1;` were unsupported with a receiver that is not
    dependent too (the earlier wording here, "with a receiver that is not
    dependent both work", was wrong). Now every expansion is spliced into
    the token stream (`splice-basic.C`), and the dependent case works
    through rest-of-block deferral.
103. **Resolved (round 2026-12-02 b).** Was: the "no return statement"
    checks ran on the template definition and did not see a deferred
    expansion. Now they run at instantiation for a function with a
    deferred region (`defer-block-1.C`, `defer-block-neg.C`).
104. **(Superseded, round 3: looked up at the instantiation as of the
    start of the region, item 500 ff.)** **The raw-token macro of the enclosing scopes is looked up at the
    definition** (it is an unqualified name without argument-dependent
    lookup, as in hand-written code); only whether it is used, that is,
    whether the receiver's class has member macros of that name, is
    decided at instantiation. A macro declared after the template is
    not found.
105. **`t.name<targs>!(...)` with a type-dependent receiver** is always
    an expression macro call (selected at instantiation); a raw-token
    member macro is not considered. Template arguments on raw-token
    macros are not supported anyway (item 79).
106. **Statement position needs an unqualified or namespace-qualified
    name** (item 86): `x.Base::set!(1);` is parsed as an expression, so a
    raw-token member macro of `Base` whose expansion is a statement is
    an error there, in and outside templates.
107. **What counts as a raw-token member macro**: a static consteval
    member function (not a member template) whose first two parameters
    are `std::meta::token_sequence` and whose other parameters have
    default arguments. A member that is not a macro is ignored
    completely: it does not hide a macro of a base class or of an
    enclosing scope either (ordinary name lookup would stop at it).
108. **One more tentative parse per `x.name!(...)` statement**: at the
    start of a statement the receiver is parsed once to learn its type
    (member macros first), also when no member is involved.
109. **(Round 3: every macro call in a template now runs once per
    instantiation.)** **A deferred macro runs once per instantiation**, not once per
    call in the source; a macro with side effects (`queue_injection`,
    counters) sees the difference.
110. **`goto` labels in a deferred statement expansion** were not
    tried. `break`, `continue` and `case` work (the parser's loop and
    switch state of the call is recorded).

## M6: templates

111. **Packs are not visible by name in tokens injected at instantiation.**
    A template parameter pack (`sizeof...(Ts)`, `Ts...`) is "not
    declared"; a function parameter pack (`ts`) likewise (GCC names the
    instantiated parameters `ts#0`, ...). Everything else is bound by
    name. Work around by interpolating: build the tokens from reflections
    or values in the block (`template-tuple.C` does). Binding packs needs
    the spike's "retemplate" scheme (parse as a template, substitute at
    once), which costs `typename`/`template` in the tokens.
    Test: `template-neg.C`.

112. **Injected members are checked eagerly**: changed (M6 follow-up).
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

113. **Never a substitution failure.** Errors in injected tokens are hard
    errors, also when the instantiation was triggered from a SFINAE
    context or a requires-expression (the parser has no `complain`).

114. **The template's own code cannot name what a block injects**, in
    class and function templates alike (two-phase lookup; P4380R1 §2.1
    notes the problem and leaves it). Inject the using code as well.
    Declarations injected into a function body are visible to later
    injected tokens of the same block scope only.
    Tests: `template-template-late-name-lookup.C`,
    `template-function-template-nondependent-block.C`.

115. **`break`, `continue`, `case` in statements injected at instantiation**:
    fixed (M6 follow-up). The loop and switch context of the block is
    recorded when the template is parsed. Test: `template-loop-context.C`.

116. **Where lookup happens is GCC's point of instantiation.** For function
    templates usually the end of the translation unit: later declarations
    are found, and `queue_injection(ns, ...)` from a function template
    body takes effect only then (a `static_assert` right after the first
    use does not see it). `constexpr` functions needed in a constant
    expression are instantiated earlier. Same program, different result
    depending on how the function is first used.

117. **Parameter names are bound, not hygienic.** Any `T` in the tokens
    that is not a member of the class means the template argument, also in
    tokens made by a library function that meant some other `T`. A
    non-type parameter is bound as a constant of the argument's value (a
    prvalue; for a class-type parameter the template parameter object's
    identity is lost).

118. **An access specifier in injected tokens**: fixed (M6 follow-up). It
    lasts until the next access-specifier written in the template, as
    outside templates. Not covered: a member enumeration of the pattern
    that follows keeps its written access. Each access-specifier written
    in a class template now adds an entry to `CLASSTYPE_DECL_LIST` (with
    `-ftoken-injection` only); module streaming of such a class was not
    tried. Test: `template-access-specifier.C`.

119. **Not tested**: modules and PCH; `#pragma` in the tokens (segfaulted
    in the spike); blocks in local classes of function templates; friend
    declarations and deduction guides in injected tokens; a generic lambda
    whose block names an enclosing local it captures only implicitly (the
    spike found that impossible); explicit instantiation definitions were
    only compiled, not linked across translation units; unions; constraint
    checking order when an injected member is needed while the class is
    still being instantiated.

120. **A block that depends on no template parameter is still evaluated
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

## X5 (`-fsplice-ctor-dtor`)

Commands for these items use `-std=c++26 -fsplice-ctor-dtor`.

121. **`[:R:]{args}` with a dependent splice is not parsed** ("expected ';'
    before '{' token", then "a splice of constructor ... must be followed by
    an argument list" at instantiation). Braces are taken only after a
    splice already known to designate a constructor; see X5 decision 8.
    Use parentheses in templates.

122. **Corners of the braced form** (it is list-initialization with the
    spliced constructor, X5 decision 8). An empty list and a list for an
    aggregate class are passed as plain arguments: `[:il_ctor:]{}` is a call
    with no arguments ("no matching function"; write `[:il_ctor:]({})` for
    an empty list), and `[:copy_ctor_of_aggregate:]{a}` is
    `[:copy_ctor_of_aggregate:](a)`. A mismatch names the list, not the
    elements (`no matching function for call to
    'S::S(<brace-enclosed initializer list>)'`). Narrowing of a non-constant is the `-Wnarrowing` warning,
    not an error, as for `T{x}` in GCC.

123. **Access is checked for a destructor splice.** `p->[:private_dtor:]()`
    is "is private within this context", although a constructor splice does
    not check access. This is what member function splices in a class member
    access do in this implementation (`p->[:private_memfn:]()` is rejected
    the same way, with or without the flag), and the destructor follows
    them. P2996 says a splice does not check access, so the existing
    behaviour may itself be a bug; unresolved which way to go.

124. **A parenthesized callee is rejected**: `([:ctor:])(1)` and
    `(p->[:dtor:])()`. The check is "the token after the splice is `(`".

125. **Not tried**: modules and PCH (a `SPLICE_EXPR` with the new flag bit
    is streamed like any other lang flag, unverified), coroutines, inherited
    constructors (`using B::B;` and a reflection of the inherited
    candidate), constructors of classes with virtual bases called from
    inside another constructor, `-fno-elide-constructors`, GC stress.

126. **Found while testing, not caused by X5** (same with `-freflection`
    alone): `^^T::~T` with a dependent `T` inside a template is an ICE in
    `tsubst_expr` (pt.cc, `BIT_NOT_EXPR` case, `gcc_checking_assert
    (no_name_lookup_flag)`); use a consteval function that finds the
    destructor with `members_of`. And reading an object allocated with
    `std::allocator` after `p->~T()` for a trivial `T` in a constant
    expression is an ICE in `cxx_eval_constant_expression` instead of an
    error (also with the plain `p->~T()`).

## M10: declaration cloning

127. **Dependent expressions and complex dependent types are carried as
    trees, valid at one template depth only** (IMPLEMENTATION_NOTES M10,
    "What a dependent tree in a token means"). A clone of a function
    template injected where its template parameter list is deeper or
    shallower than the source's (into a class template: M6) would bind
    dependent default arguments, constraints, `decltype`, array and
    function types to the wrong parameters or ICE in `tsubst`. Nothing
    checks the depth. Members of a class template *pattern* cannot be
    reached at all (no reflection of them outside the template).

128. **`display_string_of` of a head does not show the clone's names inside tree
    tokens**: a constraint prints as `requires(__container_compatible_range<_Rg, int>)`,
    a dependent default as `T()`, with the source's parameter names, and
    names lose their qualification. A string default argument prints
    without quotes. The tokens are right; the text is not re-lexable.

129. **noexcept is always stripped**; `make_noexcept` cannot restore a
    conditional `noexcept(expr)`.

130. **Constraints.** A trailing requires-clause of a non-template member
    is dropped (decision 17). A type-constraint on a template parameter
    becomes a requires-clause after the template head, which is
    equivalent for satisfaction but not the same declaration for
    redeclaration matching or subsumption ordering against the source. A
    constrained `auto` return type loses its constraint
    (`auto`). `template_parameter_list_for` drops constraints.

131. **Default arguments not cloned or cloned weakly.** A default argument
    of a member function of a class that is still being defined
    (`DEFERRED_PARSE`) is silently left out. Default arguments are the
    source's expression tree: no access check and no name lookup happen
    again (intended), but the tree is shared with the source function,
    and a braced-init-list with designators loses them. A lambda in a
    default argument was not tried.

132. **Template parameters.** The parameters of a template template
    parameter are written without names and without defaults; a type in
    them that depends on another parameter of the same inner list is a
    tree. The type of a constant template parameter loses its typedef
    name (`std::size_t N` is `long unsigned int T1`). Only the innermost
    template parameter list is cloned.

133. **`forwarding_call_for` limits**: the receiver must be of the source's
    class when the member is cv- or ref-qualified (decision 7); a
    template whose non-deducible parameter comes after a pack gets no
    explicit template arguments (the call then fails to deduce); with
    `{.forward = false}` an explicitly passed parameter that is also the
    `T` of a forwarding reference `T&&` cannot bind; C variadic arguments
    are not forwarded; a constructor is an error; the call does overload
    resolution by name again instead of naming the source function, so a
    better match among the source class's overloads would win (not seen:
    the clone's parameter types are the source's).

134. **Not cloned**: destructors (error), attributes, `virtual`, `inline`,
    `friend`, `final`, contracts, explicit(bool) conditions (`explicit`
    is all or nothing), deduction guides, lambdas. A function with a
    deduced return type that has not been deduced clones as `auto`; once
    deduced, as the deduced type.

135. **Misuse is a hard error, not `std::meta::exception`** (decision 3),
    and several messages name the builtin (`'__builtin_token_seq':
    argument is not a declaration description`). Splicing a description
    says "cannot use a data member specification in a splice expression".

136. **Descriptions are not mangled or streamed** (`sorry` as a template
    argument, like token sequences), and are not in `std.cc.in`.

137. **Nothing can precede `\(d)` for a template**, and `constexpr \(d)`
    is a duplicate-specifier error when the source is already `constexpr`
    (decision 1); there is no way to ask for the head without its
    decl-specifiers or without its template head.

138. **Explicit template arguments of member calls always use
    `.template`**, and the member is found by the source's name in the
    receiver's class: if the receiver's class is derived and hides the
    name, the hiding function is called.

139. **Not tested**: clones under GC stress, in modules, of functions with
    C linkage, of coroutines, of members of unions or local classes, of
    function templates with a template-head on an outer class (member of
    a member template).

## X1

All commands here assume `-std=c++26 -ftoken-reflections` and
`#include <meta>`.

140. **Memory: the whole main token buffer is kept twice, and the copy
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
    After the integration merge the copy is shared with M7's when
    `-fproc-macro` is also given (item 61), so it exists at most once.

141. **Only tokens of the main buffer are recorded**: resolved by
    `decorators-2` (2026-12-02) for buffers of injected tokens (queued
    injections, macro expansions, decorator results, copies of user code
    that decorators re-emit): see IMPLEMENTATION_NOTES, "X2 round 1 b".
    Still not recorded: a range that spans two buffers (a splice jump
    between its ends) and tokens of buffers that are not injected buffers.
    What it was: a function, default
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

142. **A defaulted parameter after a function parameter pack is not
    found in a specialization.** The parameter is looked up by position in
    the pattern, and a pack shifts positions.
    `template <class... Ts> int f(Ts... ts, int last = 42);`
    `default_argument_of(parameters_of(^^f<int, long>)[2])` throws although
    `has_default_argument` is true.

143. **A function's body is not available inside the function, and a
    member function's body not inside its class.** The range is recorded
    when the parser has finished the body; bodies of member functions
    defined in the class are parsed at the end of the outermost enclosing
    class. `struct S { void f() {} static constexpr auto b =
    function_body_of(^^f); };` is an uncaught exception.

144. **`#pragma` inside a body** comes back as pragma tokens that print as
    `<pragma>` (M1 item 2). `int f() {` / `#pragma GCC diagnostic push` /
    `return 1; }`.

145. **Tokens are GCC's, not the source spelling** (as for every sequence,
    M1 "Equality"): `int f(int a = 0x10)` gives `16`; a floating literal
    prints as `5.0e-1`; `"ab" "cd"` is two tokens. Alternative tokens and
    raw strings keep their spelling.

146. **The contents of a nested token sequence literal are returned raw.**
    The body tokens of `consteval auto gen(int n) { return ^^{ int v =
    \(n); }; }` are 15 tokens including `^^`, `{`, the backslash (kind
    `unknown`), `(`, `n`, `)`. That is the same as the M2 form of a nested
    literal, so it equals `^^{ { return ^^{ int v = \(n); }; } }`. A `$name`
    inside such a body is returned as the one identifier `$name` (the copy
    is taken before the M2 `$` rewriting, item 19). Whether such a body
    parses again as intended needs injection and was not tried.

147. **A friend function defined in a class template has no token
    reflection.** `template <class T> struct F { friend T fr(F f, T t)
    { return t; } };` with a matching namespace-scope
    `template <class T> T fr(F<T>, T);` and `F<int> x;`:
    `function_body_of(^^fr<int>)` throws. The walk from a specialization to
    its pattern (`token_refl_more_general`) does not find the friend's
    definition. A friend defined in a non-template class works.

148. **`__transaction_atomic` / `__transaction_relaxed` function bodies**
    are returned whole, keyword included; never tested.

149. **Error recovery is not considered.** After a syntax error in a body
    the recorded range ends wherever the parser stopped, and the
    per-mem-initializer entries are whatever was recorded up to there.

150. **GC rooting** (see items 1 and 25): the pristine buffer and both maps
    are GC roots; `token_refl_build` holds a new token vector in a local
    until `build_token_seq_reflection`, with no allocation of anything else
    in between.
    One pass over 8 of the positive tests (`function-body`, `templates`,
    `misc`, `default-argument`, `member-initializers`, `lambdas-and-
    headers`, `default-initializer`, `default-argument-redecl`) with
    `--param ggc-min-expand=0 --param ggc-min-heapsize=0` gave no error and
    no internal compiler error. That is not a review.

151. **No test of `-ftoken-reflections` together with injection**, because
    this tree has none. The two exit examples of the milestone (logging
    wrapper, moving initializers to another class) build the token
    sequence of the new declaration and check its text
    (`exit-logging-wrapper.C`, `exit-move-initializers.C`); they do not
    compile the result.

152. **Delegating constructor: `member_initializers_of` instantiates.**
    The first element is the target constructor. For a constructor of a
    class template specialization (or a specialization of a constructor
    template) that has not been instantiated, the query instantiates its
    definition; an error in it is a hard error at the query and cannot be
    caught (`member-initializers-delegation-neg.C`). For a constructor
    template asked as a template the call throws "the target of a
    delegating constructor of a class template is known only at
    instantiation" and gives no entries at all, although the wording says
    "class template" also for a constructor template of an ordinary class.
    The target is taken from the initialization `perform_target_ctor`
    built (first call to a constructor of the class); a delegation whose
    initialization contains no such call (never seen) also throws. Not
    tested: delegation in code parsed from injected tokens, inheriting
    constructors as targets, a delegation to a constructor template (the
    target is then the selected specialization).

153. **`member_initializers_of`: dependent bases and pack expansions are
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

154. **A function-body reflection is hidden from other metafunctions by
    replacing its handle, per argument.** Only direct `info` arguments are
    covered. A body reflection inside a range of `info` (`substitute`,
    `can_substitute`, `reflect_invoke`-like arguments) is not neutralized
    and is then treated as a reflection of a strange kind by code that
    looks at the handle only; not tested. `identifier_of` and `parent_of` throw;
    `source_location_of` returns a default location and `can_substitute`
    with a body in the argument range returns without an exception.

155. **Mangling of a body reflection as a template argument** is `fb`
    followed by the function's encoding; not demangled by anything, and
    for the body of a function template it is the same as for the
    template's pattern declaration. Only exercised by one variable template
    in `function-body.C`.

156. **Class definitions: what `member_specification_tokens_of` does not
    give.** No class name, `final` or class attributes; the base-clause
    and the class-key are separate (`base_clause_tokens_of`, item 160;
    `class_key_of`, item 161). The tokens
    are the member-specification as written, so access defaults are
    implicit: the members of a `class` copied into a `struct` change
    access unless the caller uses `class_key_of`. Names are not qualified or resolved (`T`, a typedef of the
    enclosing class, a macro-expanded name). Items 144-146 apply (pragmas,
    GCC spellings, nested token sequence literals).

157. **`class_definition_of` instantiates the class** (`complete_type`)
    when the argument is a specialization, and errors of that
    instantiation are hard errors, not exceptions. A specialization asked
    before a later, better matching partial specialization is declared is
    ill-formed in C++ anyway; here it silently keeps the earlier choice.

158. **Not available for**: enums (out of scope), closure types, classes
    completed by `define_aggregate`, classes that will come from injected
    code (item 141), a class from inside its own definition (default member
    initializers and static member initializers are inside; member
    function bodies are parsed after the closing brace, not tested).
    Type-only queries such as `is_class_type(def)` throw rather than
    return false. Local classes of function
    templates and member classes of partial specializations were not
    tested.

159. **Mangling** of a class-definition reflection as a template argument
    is `cd` + the type's mangling (project invention; one variable
    template in `class-definition.C` uses it).

160. **`base_clause_tokens_of` returns the pattern's tokens for a
    specialization.** `template <class T, class... Bs> struct Tmpl :
    Mixin<T>, Bs... {};` gives `Mixin<T>, Bs...` for `Tmpl<int, A, B>`;
    pasted into a non-template class it does not compile. Names are not
    qualified (a base found by lookup in the enclosing class or namespace
    of the original may not be found where the tokens are used). The
    range is recorded even for a class-head whose class is then not
    defined because of an error. Not tested: a local class of a function
    template, a member class of a partial specialization, `decltype` /
    splice base-specifiers.

161. **`class_key_of` is derived, not recorded.** It reads
    `CLASSTYPE_DECLARED_CLASS` / `UNION_TYPE` of the type whose definition
    was found. A union cannot be a specialization of a non-union template
    (GCC rejects it), so the union case is only tested for plain and
    nested unions. The enumerators are `class_`, `struct_`, `union_`
    (0, 1, 2); the names are this project's. Not tested: local classes of
    function templates, member classes of partial specializations.

## X4 native_call

162. **No positive dg test.** A working `native_call` needs a shared
    library built before the test; only the error paths are in
    `g++.dg/token-injection/native-call-*.C`. The positive path is the
    CMake example in `contrib/token-injection/example` (CTest), run by
    hand.
163. **An exception leaving a native function kills the compiler**
    (`terminate`, then "internal compiler error: Aborted"). So does a
    crash in it; it runs in the compiler process with no isolation.
164. **A failing evaluation can call again.** When the constant evaluation
    around a `native_call` fails for another reason, GCC evaluates the
    expression again to print diagnostics (up to three times), and the
    native function runs each time. Errors of `native_call` itself are
    printed up to three times for the same reason.
165. **Host only.** The library runs in the compiler: it must be built for
    the host. Cross compilers need a second, native toolchain for the
    macro library; `NativeMacros.cmake` does not handle that.
166. **libstdc++ of the macro library.** cc1plus has its own libstdc++
    linked statically and exports some of its symbols; libraries are
    loaded with `RTLD_DEEPBIND` so that they use the libstdc++.so they
    were linked against, which must be found at load time (rpath or
    `LD_LIBRARY_PATH`). Two libstdc++ copies in one process: fine for
    strings and file streams, untested for `std::cout`/locale use.
167. **`std::string_view` ABI is assumed**, not taken from the library:
    `{ size_t len; const char *ptr; }` in registers. Right for libstdc++
    on x86-64 and AArch64; a macro library built against another
    standard library with a different layout would break silently.
168. **Entity and value tokens lose their identity**: they reach the
    native function as printed text (`^^forty`, `^^int`, `7`), and
    returning that text does not give the entity back (`^^forty` is lexed
    as a reflect-expression of the name).
169. **Not tracked as a dependency by the compiler.** `-M` output does not
    list the macro libraries or the files a native function reads; the
    CMake helper adds the library dependency, the example adds the
    embedded file by hand (`OBJECT_DEPENDS`).
170. **Libraries are loaded at the first call**, so a wrong path in
    `-fnative-macro-lib=` is silent in a translation unit that never
    calls `native_call`. A path without a slash is searched like a system
    library.
171. **`PUBLIC`/`INTERFACE` in `target_native_macros`** propagate the
    option only; consumers get neither the build-order dependency nor the
    recompile-on-change dependency.
172. **Speculative folds see a non-constant.** A `native_call` reached from
    an evaluation that is not manifestly constant-evaluated is treated as
    non-constant so that the function is not run twice; no case was found
    where that is the only evaluation, but if there is one the diagnostic
    will be "call to consteval function is not a constant expression".
173. **Modules and PCH**: untested. No `invoke.texi` entry for the flags.

174. **Windows: MinGW-built macro DLLs only, for C++-linkage functions.**
    Their lookup uses the Itanium mangled name, which a DLL built by MSVC
    (or clang-cl) does not have. Since the round of 2026-12-02 c the
    interface is `native_result fn(const char*)` and a function declared
    `extern "C"` is looked up by its plain name, so such a function can
    come from a DLL built by any compiler (not tried on Windows in that
    round). Item 166
    (`RTLD_DEEPBIND`) does not apply on Windows; instead the DLL must find
    its own C++ runtime, hence `-static` (IMPLEMENTATION_NOTES, Windows
    hosts).
175. **Windows: ANSI paths.** `LoadLibraryExA` takes the path in the ANSI
    code page; a path with characters outside it fails to load.
176. **Windows: the package must be unpacked to a short directory.** Not
    specific to native_call: the driver reaches the target libstdc++
    headers as `<pkg>/bin/../lib/gcc/x86_64-w64-mingw32/17.0.0/../../../../include/c++/17.0.0/x86_64-w64-mingw32/bits/...`,
    which passes MAX_PATH (260) when `<pkg>` is longer than about 145
    characters ("bits/error_constants.h: No such file or directory").
    Workaround: unpack higher up, or add
    `-isystem <8.3 short path of pkg>/include/c++/17.0.0/x86_64-w64-mingw32`.

## Integration (2026-12-01)

177. **A receiver macro in tokens injected into a template followed member
    first**: resolved by the mainline round of 2026-12-02 (`!` matches
    macros only; a type-dependent receiver waits for instantiation), so the
    injected call and the call written in the template now agree
    (`integration-receiver-injected.C`). What it was: M6 parses injected tokens at instantiation as non-dependent
    code, so for `held.name!()` the member-first rule of the mainline
    follow-up applies: if the receiver's class has a member `name`, that
    member is selected (and is an error unless it is an annotated
    expression macro), even when a raw-token macro `name` is visible. The
    same call written in the template body itself expands the raw-token
    macro when the template is parsed (item 84). So moving code from a
    template into injected tokens can change which macro a call means.
    `integration-template-macros.C` uses a macro name that is no member.

## Round 2026-12-02 b: splicing, rest-of-block deferral, bracketless calls

178. **Macro calls are recognized at fixed places**, not at every token:
    the start of a statement, declaration, member-declaration,
    decl-specifier-seq, type-specifier-seq, cast-, unary- and
    postfix-expression, and after an operand of a binary expression.
    Elsewhere (`void g(int close!());`, after a declarator, inside a
    template-argument-list that is not parsed as an expression) the call
    is not expanded and the `!` is a syntax error.
179. **A splice is permanent, also under a tentative parse.** The macro is
    evaluated once, at the first parse that reaches it; if that parse is
    abandoned the expansion stays in the token stream. A macro whose
    expansion depends on state changed between the two parses is not
    evaluated again.
180. **The C macro pitfalls are back**: `id!(1 + 2) * 3` is 7,
    `count(pair!())` with `^^{ 1, 2 }` has two arguments, a statement
    macro with two statements under an unbraced `if` puts only the first
    one under the `if`, `-x.m!()` passes `x` (not `-x`) as receiver, and
    the receiver of the second call of a chain is the expansion of the
    first. By decision; macro authors parenthesize.
181. **Operator form: the operands are those of the parse before the
    expansion.** `w5 - w3 * 4` selects `operator-` for `w5` and `w3 * 4`
    (an error if `W` has no `operator*`), although the expansion
    `w5.v - w3.v * 4` would parse. After the expansion no selection is
    revisited, by decision.
182. **A type-dependent operator-form call is not spliced**: fixed for
    statements of function templates (round 2026-12-02 c, item 197).
    Still one expression parsed at instantiation: operator expressions
    and dependent macro calls outside a block of a function template
    (mem-initializers, default member initializers, default arguments,
    variable templates).
183. **(Superseded in part, round 3: names in a region are looked up as of
    its start; ADL at the instantiation, item 501.)** **A deferred region is not checked at the definition** and its names
    are looked up at instantiation (not two-phase), including the
    non-dependent statements after the dependent call:
    `return call!(v) + call!(0);` expands both calls at instantiation
    (`macro-expr-dependent.C`). Non-dependent macros in the region run
    once per instantiation. Diagnostics of the statement that contains
    the dependent call are thrown away at the definition.
184. **(Superseded, round 3: detected by the lookup mark.)** **"Declared after the template" is detected by source location**:
    in a deferred region a namespace-scope raw-token macro whose
    declaration is after the call is rejected. A macro declared after the
    template that is reached through the expansion of another macro is
    not detected, and expression macros (found by overload resolution at
    instantiation, ADL included) are not checked.
185. **Bracketless calls**: `x.name!= y` is `x.name != y` (the lexer makes
    `!=`); `x.name![0]` passes `0` as arguments; `1.plus!(2)` is one
    pp-number followed by garbage. The token-sequence-member fallback of
    `obj.name!` is tried when name lookup finds no macro named `name`
    (no member macro, no raw-token macro, no annotated function in
    scope); an annotated free function that only ADL would find loses to
    the member. With a type-dependent receiver outside a block (item 182)
    the fallback is not tried.
186. **(Resolved in blocks, round 3: a region expands it with the known
    arguments.)** **A token sequence variable whose value depends on a template
    parameter** (`dep!`) is still "not implemented"
    (`seq-var-neg.C`); rest-of-block deferral is not triggered by it.
187. **Braces in spliced expansions.** A token sequence literal has
    balanced braces; an expansion made with `tokenize` can open or close
    a block, within the limits of items 199 and 200. A member function
    body or default argument saved unparsed (the usual late parsing of
    class members) is saved as written; macro calls in it are expanded
    when it is parsed.
188. **`co_return` in a statement expression with `co_await`** is lowered
    by a small addition to coroutines.cc (`co_return_in_expr_walker`);
    only what `bracketless-coroutine.C` needs was tested (no awaits in
    the operand of that `co_return`, no cleanups between).

## X2 `class(metafn)` (2026-12-02)

189. **Prototypes mangled like the real class**: fixed (user decision
    2026-12-02). Every prototype is in a reserved scope of its own
    (IMPLEMENTATION_NOTES, X2, "Reserved scopes"); `mangle.C` links two
    translation units in which prototypes and real classes, chain stages
    and two specializations all emit symbols. What it was: a prototype was
    a class named `Name` in the scope of the definition, so a symbol
    emitted for both got the same assembler name ("Two symbols with same
    comdat_group").
    Left over: argument-dependent lookup for a prototype type looks in its
    reserved namespace (empty), not in the namespace of the definition.
190. **The class-head is parsed once per class.** The copied head (base
    names, attributes, `alignas`) is parsed again for every intermediate
    prototype and for `Name`: a warning in it is given that many times, and
    a lambda in it gives a different closure type each time.
191. **Class templates: the prototype is a re-parse, not an
    instantiation** (decision in the X2 section): the written body is not
    checked at the definition, `template_of(proto)` throws, `Box<U>` in the
    written body does not name the template.
192. **Not supported: `class(...)` on a member class of a class template
    and on a local class of a function template** (`sorry`), and on
    explicit or partial specializations (error).
193. **Resolved (decorators-2)**: X1 records ranges in injected buffers
    now, so a decorated class in injected tokens, a macro expansion or a
    copied body has its tokens. What it was: a class(metafn) definition
    that is itself in injected tokens or a
    macro expansion: its first prototype is parsed from that buffer, so
    X1 has no tokens for it and `member_specification_tokens_of` on it
    throws (item 141). Prototypes of later stages and of class templates
    are recorded explicitly and are not affected.

## Round 2026-12-02 c

194. **`source_text_of`: text of preprocessed tokens is not the written
    text.** When a token of the sequence comes from a preprocessor macro
    expansion, the result is the tokens after preprocessing with the
    spacing of `display_string_of` (`100 +((3) * 2)`), and the sequence
    must be a run of consecutive tokens of the translation unit. Without
    such a token it is the written text. The two cases differ in spacing
    and comments.
195. **A preprocessor macro that expands to nothing** (`^^{ a EMPTY b }`):
    fixed in round 2026-12-02 d (one piece by the consecutive-run rule;
    the text is `a b`). The same for a directive between the tokens.
196. **Location-based.** "One piece" is decided from token locations. Two
    expansions of the same preprocessor macro have distinct locations, but
    a sequence whose first token's location occurs earlier in the
    translation unit (tokens of a header-defined macro body with
    `-ftrack-macro-expansion=0`) is matched at the first occurrence only.
197. **Operator macros in templates: what the abandoned statement did.**
    The statement is substituted until the operator macro is selected and
    then dropped. Its diagnostics are discarded (also warnings of that
    stretch; the parse gives them again if they are real), but other side
    effects of the substitution stay: instantiations it caused, lambda
    closure types it made (the parse makes new ones), a label it defined
    (then the parse defines it again: error). Statements after it in the
    block are parsed at the instantiation, not checked against the
    definition context (names are looked up at the instantiation, like the
    rest-of-block deferral, item 180).
198. **Operator macros in templates: only block statements.** See item 182.
199. **Escape check: what is not checked.** Only the closing brace of
    function bodies (lambda bodies included), class bodies and namespace
    bodies. An expansion can still close an enum body, an initializer
    list, a linkage specification (`extern "C" {`) or an ordinary block
    opened in the source. A `}` from an expansion is compared with its
    `{` by buffer: braces of two sequences concatenated inside one macro
    are in one buffer and count as balanced there.
200. **In a template, an expansion that waits for the instantiation cannot
    close a block opened before it**, although the same call is accepted
    outside a template: the deferred region is delimited by the braces of
    the source ("cannot be delimited" / "closes the block" errors).
201. **Lex-only text.** `tokenize` and native results: `__LINE__`,
    `__FILE__`, `__COUNTER__` and the like are plain identifiers; `#` and
    `##` are tokens (`#` is an error when parsed); `_Pragma` is not
    processed. The lexer state used (`parsing_args = 1`) is libcpp's
    function-like-macro lookahead mode, used here for something it was not
    made for; only the tests of this round cover it.
202. **`native_result` failure marker.** The failed call is represented
    inside the compiler by a one-token sequence (`CPP_OTHER` at
    `BUILTINS_LOCATION`); user code calling `__builtin_token_seq (10, …)`
    directly would see it as a token sequence.
203. **Native functions: no check of the definition.** The declaration is
    checked; that the function in the library really has that signature
    cannot be (the mangled name has no return type, an `extern "C"` name
    has nothing). A library still returning `std::string_view` is called
    wrongly without a diagnostic.

## Round 2026-12-02 d (fixes from the combination test)

208. **`decltype` with a macro call: the operand is parsed twice** at the
    parse (once for the expansions, then by GCC's three attempts), so
    what the first parse does stays (lambdas, instantiations) and a hard
    error in the operand is given twice. The trigger is a token scan for
    `name !`, `template-id !` or `> !` up to the closing parenthesis.
209. **A macro call that waits for an instantiation in a declaration is
    not SFINAE.** `template <class T> auto f(T t) -> decltype(t.m!())`:
    errors in the expansion at substitution are hard errors, where
    `decltype(t.m)` would remove the candidate. (Mangling: resolved, see
    IMPLEMENTATION_NOTES "Stable mangling of waiting macro calls"; the
    symbol no longer has the number of the call in the translation unit.
    What is left: the unparsed tokens of a raw-token macro are mangled by
    their spelling, so renaming a template parameter or a function
    parameter named in them changes the symbol, and the 64-bit hash can
    collide; parsed arguments of an expression macro are mangled as
    expressions, so `m!((t))` and `m!(t)` get the same symbol although the
    macro sees different tokens.)
210. **Parameters for a waiting call outside of a body**: stand-ins with
    the substituted type (copies of what `tsubst` makes), only for
    non-pack parameters of the function being declared; not `this`, not
    the parameters of an enclosing lambda or of a requires-expression.
211. **`source_text_of` of consecutive preprocessed tokens is not the
    written text** (item 194) now also when a directive or an empty macro
    lies between the tokens: `x + z`, not the lines with `#if`.
212. **Marked locations.** Tokens of an expansion have ad-hoc locations
    with the buffer number in the discriminator field (three ad-hoc
    entries per token of every expansion). Code that compares token
    locations by value has to use `get_pure_location` (done for the
    consecutive-run check). A range whose caret is in an expansion and
    whose start or finish is outside of it is reduced to the caret, so the
    range of an enclosing expression starts at the call
    (`1 plus1!() == 3` is underlined from `plus1`). The mark is removed by `assign_discriminator`;
    a middle-end place that reads discriminators before that pass, or
    debug information made without it, would see it (not observed).
    Ranges made without `make_location (caret, start, finish)` (for
    example `make_location (caret, source_range)`) are not checked.
213. **"in expansion of macro" for an exception** is added only for a
    macro called inside another expansion; a failing call at the
    outermost level has the error at the call and no note.
214. **`has_definition`** is a project function (not in P2996). For a
    member function template or a member of a class template that is not
    instantiated it reports the pattern. It does not distinguish "defined
    later in this translation unit" from "never defined": it is the
    state at the evaluation.
215. **Lex-only text: warnings of the lexer are dropped** together with
    the preprocessor's (for example the one for a `/*` inside a comment);
    errors are kept.

## Decorators (X2 round 1, 2026-12-02)

204. **A member function prototype has no body when the decorator runs**:
    member function bodies wait for the outermost class, so a decorator on
    a member function sees its declaration only (`function_body_of`
    throws). Since combination test round 2 the bodies and
    mem-initializers of member prototypes are not parsed at all (they name
    members of the real class, not of the reserved class).
205. **At block scope and in class templates, intermediate results must
    be one class definition**; base-clauses in decorator results of class
    templates are ignored (the bases come from the template-head).
206. **Templated entities**: decorators inside a class template body or a
    function template body are a `sorry`; function templates, variable
    templates, concepts, variables, enumerations and namespaces are "not
    implemented yet"; `@m template <...>` (transforming a template) is
    reserved.
207. **The prototype's declarators and side effects stay in the reserved
    scope**: `@m struct S { } s;` declares a hidden `s` of the prototype
    type unless the decorator re-emits it; a friend declared in the
    prototype befriends the prototype; argument-dependent lookup for a
    prototype type looks in its reserved namespace.

## Decorators round 2 (2026-12-02)

216. **Only calls through ordinary overload resolution use transformed
    specializations**: `build_new_function_call` (non-member calls, ADL
    included), member calls (`build_new_method_call`, decorators-3),
    operator expressions, object calls and subscripts (`build_new_op`,
    `build_op_call`, `build_op_subscript`, combination test round 2; before,
    `x + y` silently used the written form), address-of and explicit
    instantiation. Function templates named in `decltype`-only or
    `requires` checks go through the same call path but the transformation
    then happens in that unevaluated context, with hard errors.
217. **Address-of uses the specialization's type as written**: a
    decorator that changes the signature makes `&f<int>` an error even when
    a target type would match the transformed function.
218. **Template template parameters and packs are not bound** in the
    tokens of a transformed function or variable template specialization
    (like M6, KNOWN_ISSUES 111). Fixed on branch decorator-grammar: the
    result is parsed as template code and specialized; still so for the
    levels of an enclosing class template of a member template (bound by
    name) and for decorated class templates (294).
219. **A prototype variable's constant initializer is still evaluated by
    the parser** (it is part of parsing the declaration: a `constexpr`
    initializer that is not a constant expression is an error); only its
    dynamic initialization and storage are suppressed.
220. **Void decorators**: must be `consteval`; `immediate_injection` is not
    available in them; a void-only decorator on a redeclaration that adds
    nothing to its scope is not found; void decorators on a class nested in
    another class run before the member function bodies are parsed.

## Design round on mainline (2026-12-02 e)

Items 18, 105-107 and 146 are changed by this round: macros are not
members any more (the receiver form looks at friends), and the
interpolators of a nested literal have levels.  Item 111 (packs) no longer
applies to the part of a block that waits for the instantiation; it still
applies to tokens that a consteval block injects at instantiation (the
arguments of an expression macro call that waits: resolved, 223).

221. **The part of a block that waits is parsed as template code; a macro
    call whose receiver or arguments name a pack, or are an error with the
    known arguments, stays an expression.**  Such a call cannot be expanded
    while the region is parsed (which element, or the error may be in a
    discarded branch), so it is a placeholder that is expanded when the
    region is substituted, as one expression: a raw-token macro whose
    expansion is a statement or a declaration is an error there.
222. **Diagnostics in a region lose the macro notes.**  The expansion of a
    macro in a region is parsed as template code; an error that is found
    when the region is substituted has the location of the tokens but no
    "in expansion of macro" note (receiver-in-template.C).
223. RESOLVED 2026-12-02 (IMPLEMENTATION_NOTES "Pack arguments of
    waiting expression-macro calls"): **Arguments of an expression macro
    call that name a pack** (`cnt!(ts...)`) were parsed by name at the
    substitution, where the pack is not visible.  Now `args` is assembled
    from the substituted arguments (element tokens); a receiver, or an
    operand of an operator macro, that names a pack is an element token
    too.  See 245-250 for what remains.
224. **typename is optional in a region, template is not.**  A qualified
    name with a dependent scope is looked up with the known arguments to
    see whether it is a type.  A member template (`T::tmpl<int>`,
    `t.f<int>()`) still needs `template`; before this round the region
    was parsed with the arguments bound and neither was needed.
225. **Declarations that are in scope of a region without a template
    pattern** (variables that a consteval block injected earlier into the
    same instantiation) are seen as themselves, with their real types:
    code that uses them is checked when the region is parsed.
226. **Lambdas, local classes and labels in a region** are created as
    template code inside a function that is not a template pattern.
    Combination test round 2 fixed and tests structured bindings, implicit
    and explicit captures (`[&]`, `[=]`, generic, `-> int`, a captured
    reference), labels and `goto`, local typedefs and a local class with a
    static member function (`deferred-region-constructs.C`). An operator
    in a lambda of a region that names an init-capture is not probed for an
    operator macro; a qualified name whose scope is a local class of the
    region is looked up in the pattern.
227. **Known-argument probes instantiate.**  To see which macro a call or
    an operator in a region selects, the receiver, the arguments or the
    operator expression are substituted once more with the arguments in an
    unevaluated context; what that instantiates (class templates, lambdas
    in the operands) stays.
228. **operator-> cannot be an expression macro**: macros are not members
    and this operator cannot be a non-member.  With the annotation,
    operator=, operator[] and (since 2026-12-02) operator() may be
    non-member friends or namespace-scope declarations.
229. **A friend expression macro declared without `= default`** gets the
    P2996 error "annotation applied to non-defining friend declaration"
    and not the macro error.
230. **`d.Base::g!()` where g is an ordinary member function** says that
    g is a member function and macros are declared at namespace scope;
    `p.f!()` in the same situation says that macro f has not been
    declared.
231. **A raw-token macro reached by a using-directive wins over an
    expression macro found by argument-dependent lookup** in the receiver
    form (scratch/combo/r_lookup.C, last case): not in the list of
    decisions, unchanged.
232. **Without -fproc-macro an expression or operator macro declaration
    cannot be written**: `consteval name!(...) = impl;` and
    `consteval operator@(...) = impl;` are then ordinary syntax errors
    (since 2026-12-04; before, the annotation form gave "cannot be
    defaulted").
233. **Interpolation levels are counted from the literal the tokens are
    written in.**  A `\^(e)` that reaches the literal it belongs to
    through a sequence built by other means (concatenation, tokenize) is
    counted where it is finally parsed; the diagnostic for a level that
    does not exist names the macro expansion when there is one.

## X5 round 2026-12-02: new with a constructor splice

234. **`new ([:ctor:])(args)` is not supported** (the parenthesized
    type-id form): "a splice of constructor ... must be followed by an
    argument list", then parse errors. Write `new [:ctor:](args)`.
235. **The splice operand is evaluated twice when it is not a constructor**:
    after `new`, `[: e :]` is parsed tentatively and reparsed as a type
    when it does not designate a constructor, and at instantiation a
    dependent `new [:R:](...)` substitutes `R` once to look and once as the
    type. Harmless for constant expressions; a diagnostic inside `e` can be
    issued twice.
236. **A constructor template needs template arguments after `new`**
    (`new [:t:]<char>(1)`, user decision), although the expression form
    `[:t:](1)` deduces them. `new [:t:](1)` is the error "a splice of
    constructor template ... in a new-expression needs template arguments".
237. **No cv-qualifiers or other specifiers with the splice**:
    `new const [:ctor:](1)` takes the type path and gives misleading errors
    ("ISO C++ forbids declaration of 'type name' with no type",
    "uninitialized const in 'new' of 'const int'"); the allocated type is
    always the unqualified class.
238. **Array form corners, not tested**: several bounds
    (`new [:c:][n][2]` would allocate `C[n][2]` and the per-element hook
    only matches elements of type `C`, so the inner arrays go through
    `build_vec_init` recursively, untested); a constructor template with
    no function parameters and explicit template arguments
    (`new [:t:]<int>[n]`) is accepted by the check and untested. With an
    implicit or defaulted default constructor every element is
    value-initialized (zeroed), as `[:c:]()` is (X5 decision 6), not
    default-initialized as `new C[n]` would be.
239. **`new [:c:][n]` in a template keeps the constructor in the
    `NEW_EXPR` initializer operand** (`NEW_EXPR_SPLICED_CTOR_P`); code that
    walks a `NEW_EXPR` and expects an initializer list there (mangling of
    `decltype(new [:c:][n])`, modules streaming of the new flag,
    `-fdump-tree-original` printing) was not checked.

## Decorators round 3 (2026-12-02)

240. **Transformed members are added to a complete class.** For a member
    template specialization the result is parsed as members of its class
    after the class is complete (like a lazily declared special member),
    under a reserved name `__decorated_<mangled name of the specialization>`.
    Only member functions and static data members may be declared there;
    a virtual function would not get a vtable slot. Helpers the decorator
    declares under other names become visible members of the class.
241. **Decorators before the template-head are minimal**: the decorator
    sees the prototype template (no template-parameter queries, nothing
    about its specializations); the prototype template is never
    instantiated; at class scope the prototype is a member template of the
    reserved nested class.
## Lexical macro lookup mode (`-fmacro-lookup=lexical`)

242. **The option is per translation unit.**  A header that declares
     expression macros or operator macros does not compile under lexical,
     and one that relies on friend association means something else (the
     receiver form finds the macro visible at the call, or nothing): there
     is no marker that says a macro is lexical or type-directed.
243. **`expr.Class::name!()`** under lexical says "macro %qE has not been
     declared" (a class has no macros of its own), without saying that the
     friend step is off.
244. **`cp_parser_macro_call_expr_macro_p`** (parser.cc) has no caller
     (older than this mode).

## Pack arguments, operator macros in folds, comma and call operators (2026-12-02)

245. **An element token is the same tree at every occurrence.**  An
     argument or operand that exists only as an entity (pack element, fold
     operand, result of an inner fold step) is evaluated once per place
     where the expansion uses it, like pasted text, and is not cached
     "first occurrence only" as tokens are.  An impl that uses the
     receiver of a fold step twice evaluates the inner step twice.
246. **An element in a lambda of the expansion** is the tree of the
     enclosing function (a parameter `ts#0`), not a name: it is not
     captured, and using it in the lambda body is an error.  Not tried.
247. **`source_text_of(args)` throws whenever an argument is a pack
     expansion**, also for the non-pack arguments of that call (all
     arguments are elements, user decision: one element per argument).
248. **Call operator macros in function templates get the arguments as
     written** (`a...` for `f(a...)`): the statement is parsed again as a
     region at the instantiation (operator marks), where the expansion is
     spliced into template code.  Element tokens are used only when the
     call expands at the substitution (a callee that names a pack,
     `(fs(1) + ...)`, or a call outside of a function body), as for the
     operands of the other operator macros that name a pack.
249. **Every call on an object of class type under `-fproc-macro`** looks
     up non-member `operator()` by ordinary lookup and ADL (the call
     operator macro candidates), and every call with a type-dependent
     callee expression in a template is noted as an operator site (an
     operator mark before its statement).
250. **Fold steps left dependent by a partial instantiation** (a fold in a
     generic lambda whose pack is expanded before the element types are
     known) are not noted as operator sites: an operator macro selected
     when they are finally substituted gives the "operator form is not
     implemented" error.  Not tried.  A subscript with several indices
     whose expression names a pack keeps its index tokens as written.

## Instantiation order for void decorators (2026-12-02)

251. **Injections that do not mention the decorated specialization are
     ill-formed NDR and not diagnosed**: a decorator of `Box<T>` that
     injects `std::hash<Pair<T>>` changes `std::hash<Pair<long>>` only in
     translation units that mention `Box<long>`; no warning.
252. **Non-type and template template arguments are not walked**: a
     reflection `^^Box<long>`, an address of a `Box<long>` object, a
     template template argument do not complete anything. An alias
     template specialization is not hooked itself; its expansion is.
253. **More instantiations than before in a translation unit with a
     decorated class template**: `std::vector<Box<S>*>` with `S` incomplete
     is now an error (completing `Box<S>`); errors in the completion are
     hard errors also during deduction. A user-written explicit
     specialization that the decorator also injects
     (`template <> struct std::hash<Box<long>>`) is now a redefinition at
     the user's declaration (its template-id completes `Box<long>` first).
254. **Non-dependent mentions inside a template definition** complete the
     specialization at the definition (as any non-dependent use that needs
     a complete type), not at the template's instantiation.
255. **Cost**: every `lookup_template_class` / `instantiate_template` in
     such a translation unit walks its arguments (nested template
     arguments included) without caching.

## Token sequences and macro state in modules

Token sequences, `late_macro_table` entries and operator sites are now
streamed (IMPLEMENTATION_NOTES, last section); item 6 is fixed for
modules.

256. **Token reflections of imported declarations are empty.** The X1
     tables (`token_refl_ranges`, `token_refl_minit_*`,
     `token_refl_delegation_targets`, `metaclass_decl_tokens`) map a
     declaration to tokens of this translation unit and are not streamed:
     `function_body_of` / `body_tokens_of` / `member_initializers_of` /
     `class_definition_of` of an entity from a module behave as for an
     entity without recorded tokens. Not tried.
257. **Decorators and `class(metafn)` on templates exported from a module**
     (`decorated_templates`, `decorated_specializations`,
     `metaclass_templates`, `decorated_class_voids`) and **lazily parsed
     bodies of member functions injected into template specializations**
     (`lazy_injected_bodies`, M6) are translation-unit-private and not
     streamed. Not tried; an importer that instantiates such a template
     probably misses the transformation or the body.  The same holds for
     `decorated_class_templates` (instantiation order for void decorators,
     251-255): an importer does not complete the specializations of an
     imported decorated class template before they are used as template
     arguments (merge of the two branches, not tried).
258. **CMI size with `-fproc-macro`**: every type-dependent operator
     expression of the module's templates, those of the global module
     fragment included (libstdc++), carries the tokens of its operands
     (`cppsyn.gcm` 4.90 MB -> 6.21 MB). The tokens are copies, not shared
     with the token buffer; nothing is written for a module compiled
     without `-fproc-macro` except one bit per expression.
259. **Dropped and duplicated details**: the deferred access checks of a
     token with `tree_check_p` (not expected in token sequence values) are
     not streamed; a `MACRO_EXPR_CALL` reached from two clusters of one CMI
     gets two table entries in the importer (harmless). A token sequence
     read from a module owns its vector (an append in the importer copies
     it once). Header units were not tried.

## Interpolation of classes convertible to info (2026-12-02)

260. **The conversion error is reported inside `<meta>`**
     (`std::meta::__interp`), with "required from here" at the
     interpolation and a following "called in a constant expression"
     error, not at the interpolator itself.
261. **Conversion function templates are not seen by the ambiguity
     fallback**: a `template <class T> operator T()` that makes the
     conversion to `info` ambiguous gives "cannot become a token" instead
     of the ambiguity error.  An unconstrained `template <class T>
     operator T()` is also convertible to `token_sequence` and takes that
     case first (order 1 before 2); constrain it to `info` to get an
     entity token.

## Structured native interface (2026-12-02)

168 (entity and value tokens lose their identity) holds for the text
interface only; the structured interface carries bound elements both ways.

262. **No dg test of a structured call.** It needs a shared library; the
     positive path, invalid handles and the version check are CTests of
     `contrib/token-injection/example`. dg covers selection and signature
     errors only.
263. **Not compiled or run on Windows** in this round. No `_WIN32` code
     was added (the call goes through the function pointer type, as for
     the text interface), and `parser.cc` includes the C header from
     `contrib/` by a relative path: a source tree without `contrib/` does
     not build.
264. **Token and sequence handles are never reused within a call**
     (reflection handles are, version 2): every `seq_at` makes a new
     entry, and a loop that asks for the same token a million times grows
     the table until the call returns. There is no function that compares
     tokens.
265. **API gaps.** The fast-path member listings are unchecked (`invoke`
     takes an access context); no source locations, `split_commas` or
     token equality through the table. `invoke` cannot pass an empty
     array (a range needs a type; no `std::vector<info>{}` is built), a
     token sequence or a value of class type directly (a reflection of a
     class value can be passed since version 3: it is passed as the value
     where the parameter is not `info`). Explicit template arguments
     (`extract<T>`) are possible since version 3: `substitute`, then
     `invoke_info`. Results of class type other than `string_view`,
     `std::string`, `vector<info>`, `member_offset` and `source_location`
     come back as a reflection (`reflect_constant`) if the class is
     structural; a non-structural one (`std::vector<int>`,
     `access_context`, a class with private members) fails. `lookup` parses only `a::b::c` (no template
     arguments, no operator names) and does not resolve overload sets. The `access_context::unchecked ()`
     retry happens only when no overload matches without it.
266. **Failures with std::meta meaning are not errors.** A failed query
     returns 0 / NULL and sets `last_error`; native code that ignores it
     and passes the 0 on gets the invalid-handle error at the call
     ("type_of: …" is then lost unless the code reports it). The C++ layer
     throws on every failure.
267. **`token_value_text`** spells integer and floating constants only
     (as `expr_as_string` prints them); a value token of class type and
     parse-cache elements give NULL. Value tokens and parse-cache elements
     can only be passed through (`seq_append_token`), not rebuilt.
268. **The signature check is by name**: a class `tin_result` or `tin_api`
     of the global namespace, as for `std::meta::native_result`; a
     user-defined class with that name and another layout is accepted.
269. **An exception leaving a native function** that uses the C table
     directly still kills the compiler (163); `gtl::native::run` catches them.
270. **Typed layer**: the ability set of a kind is not canonicalized (the
     order of the abilities makes the type), five kinds only; `get_parent` of a type without parent fails with a
     message, not a narrower kind.
271. **`display_string_of` of a sequence with entity tokens** prints them
     as `^^float`, which is not how they parse when injected (they are the
     entity, not a reflect-expression).
272. **`invoke` evaluates inside the evaluation of `native_call`**, with
     the same constexpr call stack and heap. A `std::meta::exception` is
     destroyed as if caught; a function that leaves other allocations or
     uncaught state behind is not handled.
273. **Diagnostics at a token in a template**: a macro argument token of a
     macro expanded at instantiation has the location written in the
     template; the instantiation context ("required from") is printed by
     the usual machinery only if the diagnostic happens inside it. Not
     tested.
274. **`depend_on_file` with modules**: the path goes to the ordinary
     dependency list; P1689 module dependency output (`-fdeps-format`) was
     not checked.
323. **Call by reflection (version 3, `std::meta::invoke`)**: non-static
     member functions, constructors and destructors cannot be called.
     Whether a reflection argument is passed as the reflection or as its
     value is decided from the parameter types of all candidates; for a
     dependent parameter (or disagreeing overloads) a value or object
     reflection becomes the value, so a function template `f(T)` cannot
     be given a reflection of a value as a reflection (substitute
     `f<std::meta::info>` first). The by-name `invoke` follows the same
     rule since version 3. Error messages give no reason for a failed
     deduction or conversion (`tf_none`). `std::meta::invoke<R>` needs R
     to match the result type exactly (modulo cv); no conversion. A
     callee whose body has errors that only instantiation shows reports
     them as hard errors, as a call written in source would.
324. **Native results by kind**: an enumeration is `INT` from the by-name
     `invoke` but `INFO` from `invoke_info` (compatibility with version
     2); a reference result is `INFO` (reflect_object) even for `int&`;
     `const char*` results are read as strings only when they point to a
     constant string (string literal or template parameter object).
325. **`lookup` of fundamental types** accepts one spelling per type
     ("unsigned long", not "long unsigned int"); compound types are built
     with the std::meta type traits through `invoke`.
326. **Wire types**: the check value hashes member names and element
     kinds, not full types: two different nested types with equal check
     values, or `int` vs an enumeration of the same size, are not told
     apart beyond their kind letters. `TIN_WIRE` takes at most 16 members
     and needs an aggregate (`from_wire` is aggregate initialization);
     `make_wire` takes all non-static data members, access unchecked.
     Native messages name the type by `wire_name` (`#T`, unqualified),
     compile-time ones by `display_string_of` (qualified). Not wire
     elements: `std::optional`, maps, arrays, pointers, `char` strings as
     `const char *`. Each compile-time encode/decode is library code run
     by the constant evaluator (the example's wire test takes about 18 s
     at -O0 checking build).
327. **Wire values in token sequences**: `\(v)` of a wire type is a value
     token holding the unevaluated call `std::meta::__wire_decode<T>
     (encoding)`; `display_string_of` of such a sequence prints the call,
     and `std::meta::constant_of` of it is not supported. `token_value`
     reads only these tokens and scalar value tokens; other class value
     tokens give 0.

## Combination test round 2

275. **Decorators on friend declarations are not implemented**: "decorators
     on friend declarations are not implemented yet"; the declaration is
     parsed without them (`decorators/neg-friend.C`). Destructors and
     conversion functions as decorated declarations were not tried.
276. **A decorated constructor's prototype** is the constructor of a
     reserved class named like the class; it is recognized from the tokens
     (`explicit`, `explicit(...)`, `constexpr`, `consteval`, `inline`, then
     the class name and `(`); attributes before the class name are not
     skipped. Its mem-initializers and body are never parsed (as for every
     member prototype since this round), so errors in them are reported
     only if the decorator re-emits them.
277. **Receiver form as a type-id**: only a one-identifier receiver at the
     start of a type-specifier-seq (`obj.m!()`, `p->m!()`); `f().m!()` or
     `a.b.m!()` in a type-id is still parsed as a type.
278. **"macro M was declared by the result of the decorators"** is said only
     for a macro declared directly by the tokens of the final result (not
     by a queued injection or a further macro in it), and only on the "in
     expansion of macro" lines of the injection chain, not for the
     innermost macro being evaluated (`cp_macro_evaluating_name`).
279. **`[: \(reflect_constant(c)) :]`** takes the value only when the
     reflected value is itself a reflection; outside of injected tokens the
     splice is as before.
280. **Operator expressions with decorated operator templates** use the
     transformed form (216); a rewritten candidate (reversed or synthesized
     comparison) is used as written.

## Merge of pack-args and combo2-fixes (integration-4)

281. **An object call on a variable of a region initialized with a generic
     lambda is not probed for an operator() macro**: `auto l = [&](auto k)
     {...}; l(2);` after a dependent macro call.  The probe (pack-args)
     substitutes the variables that the call names (combo2-fixes
     stand-ins); a generic lambda cannot be substituted there (ICE in
     dependent_type_p), so such a variable is not known and the call uses
     the closure's own operator() (`cp_region_known_r`, pt.cc).  The same
     holds for an expression that names a local class of the template
     (`Local::f(u)`, also an operator expression with such an operand):
     substituting the class in the probe declared its instantiation before
     the region does ("conflicting declaration").

## annotate and query-driven completion (2026-12-02)

282. **Answers computed before an annotation are kept**: a constexpr
     variable, a variable template specialization or a constraint
     satisfied (or not) before `annotate` ran keeps its value (no
     invalidation); with query-driven completion this only matters for
     annotations added from outside the entity's own decorator.
283. **An annotation stays when the evaluation that added it fails
     later**, and one added from a consteval block in a template
     instantiation stays too.
284. **Not annotatable**: templates (class, function, variable templates,
     partial specializations), type aliases as such (the class is
     annotated), function parameters, base class relationships: "first
     argument of 'annotate' does not represent ...".
285. **Only friend declarations can be added to a complete class** with
     `queue_injection (cls, seq)` (no members, nested types, static data
     members); errors in the injected friends are followed by "in token
     sequence injected here".
286. **Per-specialization void decorators of function and variable
     templates still inject anywhere**: the "only its own class" rule is
     for class templates.

## Decorators on members of class templates; spliced functions (2026-12-02)

287. **Replacing decorators on members of class templates are not
     implemented**; the error comes at the instantiation of the class (none
     if the class is never instantiated), also when the decorator clearly
     returns a token sequence.
288. **Decorated nested classes, member class templates and member
     typedefs of class templates** are errors ("not implemented yet");
     members of an explicit specialization of a class template are
     ordinary members of a plain class.  A void decorator after the
     template-head of a member function template runs only for
     specializations that are used (selected by a call, named, address
     taken), not for one only reflected (`^^M<int>::h<long>`).
289. **A decorator on a member of a class template cannot inject into its
     class** (`queue_injection (cls, ...)` is for the class's own
     decorator) nor into a namespace (per instantiation).
290. **The whole call of a spliced function is unchecked**: access checks
     made while building the call (for example a private copy constructor
     used to pass an argument) are skipped too.
291. **`template [: r :]<args>(...)`** (the token before `(` is `>`) is still
     access-checked.

## Decorator grammar and template code for decorated function templates

292. **Helpers of a transformed function template get default template
     arguments**: every declaration of the result is a template with the
     template's parameters, defaulted to the specialization's arguments. A
     result that declares the same template twice (declaration, then
     definition) gets "redefinition of default argument"; a pack parameter
     has no default and is deduced as empty when a helper does not deduce
     it.
293. **Only the signature of a transformed specialization decides whether
     it is accepted**: an error in its body is an error of the
     instantiation, not a reason to discard the candidate.
294. **Decorated class templates** (per-instantiation prototypes) still
     parse the written body with the template parameters bound by name.
295. **The extent of a decorator is found lexically first**: template
     arguments by counting `<` and `>` (`>>` counts two); an expression in
     template arguments that contains `>` needs parentheses, as elsewhere.
296. **The `::` rule looks at white space**: `@ns::d ::T f();` gets the
     error that points to `@(ns::d) ::T f();`; `@ns::d::T f();` is the name
     `ns::d::T` and gets the ordinary lookup error.
297. **Attributes before decorators** are moved after them only when they
     and the decorators are plain tokens of one buffer; across a macro
     expansion: "attributes before decorators are not supported here".
     Only `[[...]]`, `alignas(...)` and `__attribute__((...))` are
     recognized before decorators.
298. **Decorator macros** are not implemented at block scope, after a
     template-head or in a templated entity; their expansion may contain
     only decorators and attributes.
299. **A decorator macro's declaration is parsed twice** (prototype, then
     the declaration with the final decorators) and the final parse comes
     from injected tokens: its diagnostics have "in token sequence
     injected here" context.
300. **Void decorators still run last and bottom-up**; `then`
     metafunctions run before them, in order.
301. **Structured results only at namespace and class scope**: block scope,
     decorated class templates and transformed function templates accept
     keep and redefine-now only.
302. **add_members inserts before the first brace group at depth 0** of the
     declaration tokens: a base-clause with braces (`struct S : B<T{}>`)
     would be taken for the class body.
303. **Token sequence mangling hashes the canonical spelling**: two token
     sequences with the same spelling and entities have the same mangling
     (they are equal for `reflect_constant` too).
304. **Members added to a completed specialization** (add_members per
     specialization) may only be member functions, static data members and
     friends, like transformed members (240); `redefine` from a
     metafunction attached by `on_instantiation` is an error.
305. **define_outside per specialization needs
     `-fdecorator-eager-instantiation`** (integration-6; on the branch it
     was always an error): from a decorator written after the
     template-head, a `then` of it, or a metafunction attached by
     `on_instantiation` it is annotate's own-class rule ("a decorator that
     runs per instantiation may only change its own class"). With the flag
     it is injected into the namespace of the class (or the given one) when
     each specialization is completed, so what it defines depends on the
     order of instantiation as for void decorators. The tokens of
     `add_members` and `define_outside` of a decorator after the
     template-head ran on the per-instantiation prototype: only entity
     tokens that name the prototype (`\(cls)`) are made to name the
     specialization; a reflection of the prototype kept in a value (a
     constant, `reflect_constant(cls)`) still names the prototype.
306. **define_outside of a member is parsed while the class is
     incomplete** (right after the member, in the enclosing namespace).
307. **Annotations survive replacement only at namespace and class scope**
     (not at block scope, for decorated class templates' specializations or
     transformed function templates). Since integration-6 a decorator that
     returns a `token_sequence` or a `decorator_result` (and a `then` or
     `on_instantiation` metafunction) is a decorator evaluation:
     `std::meta::annotate` works there, and what it adds to the prototype
     is carried like written annotations; `queue_injection` there is an
     error ("in a decorator that returns a result").

## deannotate, allow_duplicates, at_runtime (2026-12-02)

308. **deannotate is not supported on class templates** (they are not
     annotatable on this base either, 284); a specialization can be
     deannotated.
309. **at_runtime statements see the names of a namespace (enclosing the
     consteval block, the decorated declaration or the macro expansion) at
     the end of the translation unit**: not the local names of a
     block-scope consteval block or of the function a macro is expanded
     in, nor the members of an enclosing class, unless interpolated.
310. **at_runtime in a module interface or header unit** is untested; the
     variables are made where the translation unit is parsed.
311. **at_runtime (seq, false) compares with every sequence queued in the
     translation unit**, linearly.

## Merge of annotate-extras and decorator-grammar (integration-6)

312. **A deannotated annotation of a prototype stays removed** from the
     final entity also when a `keep` or `add_members` parses the
     declaration as written (`decorator_removed`, parser.cc), but a
     `redefine` after the removal makes its tokens decide: a result that
     re-emits `declaration_tokens_of(p)` brings a written annotation back.
     A removal is matched by value (type and value), not by the
     annotation's position.

## No void decorators; on_finalize, on_class_completing, on_definition, on_derived (2026-12-02)

Items 220, 286 and 300 are obsolete (there are no void decorators); 301
changes: block scope and transformed function templates accept keep,
redefine-now, on_finalize and on_definition.

313. **One extra parse per decorated declaration** that used to have only
     void decorators: every decorated declaration parses a prototype. The
     prototype is not reused as the final entity when no decorator changed
     the tokens.
314. **Per-specialization hooks run after completion**: on_class_completing
     of members of class templates, on_derived for specializations of a
     derived class template and the decorators after the head of a class
     template (decorator_result path) run on the completed specialization;
     their add_members reopen it (member functions, static data members,
     friends; no data members).
315. **members_of on a class being defined does not see member functions
     with an undeduced `auto` return type** added by an earlier
     on_class_completing metafunction (a guard by name fails; seen in
     on-class-completing.C, which spells the return type).
316. **Member decorators still run in prototypes** of a decorated class
     (their own evaluation: annotate, at_runtime from the decorator
     itself); only their define_outside, on_finalize,
     on_class_completing, on_definition and on_derived are limited to the
     final class.
317. **queue_injection (ts) in an on_finalize metafunction** goes to the
     namespace enclosing the declaration (define_outside); former void
     decorators injected into the global namespace.
318. **on_definition**: entities other than functions and classes count as
     defined; for members of class templates and in transformed function
     templates it is on_finalize; a function template declared first and
     defined later is keyed on its pattern (untested); never runs if the
     definition is not in the translation unit.
319. **The queue of on_finalize work is drained when no class is being
     defined**: a local class completed inside a member function body that
     is parsed late drains it before the remaining bodies of the outer
     class are parsed.
320. **on_derived**: once per metafunction per derived class (the same
     metafunction attached to two bases runs once); the most basic bases
     first; classes defined before the attachment are not affected; a
     derived class template is not looked at when it is defined, only its
     specializations; not run in prototypes.
321. **Class templates with decorators after the head choose the path by
     the decorators' declared type**: all decorator_result (non-dependent)
     run on the completed specialization and cannot redefine it; otherwise
     the per-instantiation prototype, with its limits (the template's name
     in its body names the prototype; no out-of-class member definitions).
322. **Annotations added to a per-instantiation prototype**
     (token_sequence path of a class template) are not transferred to the
     specialization; annotations survive replacement only at namespace and
     class scope.

## Decorators on the open entity (2026-12-02)

Branch `open-entity` (IMPLEMENTATION_NOTES "Decorators on the open
entity"). **Resolved or moot** with it: 204, 205, 207 (prototypes), 216 to
219 (transformed forms of function templates; prototype variables), 220
(void decorators), 240 (transformed members), 276 (constructor
prototypes), 278 (define_outside buffers are marked now), 280 (operator
expressions use the specialization), 285 and 304 (nothing is added to a
complete class any more: it is an error), 286, 287 (a member decorator
returns add_members: "applies to the definition of a class"), 292 to 294,
298 (decorator macros work at block scope; still not after a
template-head or in a templated entity), 299 (no second parse), 300 to
302, 307, 312, 313, 314 (per-specialization hooks run before completion),
316, 321, 322. Still open: 206 (decorators inside templated entities other
than members of class templates), 275, 288, 289, 295 to 297, 303, 305,
306, 308 to 311, 315, 317 to 320.

354. **Tests waiting for new operations** (dg-skip-if "needs std::meta::<op>
   (open-entity)"; the original test unchanged, to be ported when the
   operation exists):
   - remove: ported in `remove-2` (renamed `-remove.C`, exit-chain.C and
     exit-interface.C in place); `class-head-extras-needs-remove.C` stays
     skipped (it drops the declarators after a class);
   - set_body, set_initializer: ported on branch `set-body` (see
     IMPLEMENTATION_NOTES "set_body and set_initializer"); still skipped
     because they change a signature (remove + define_outside):
     `exit-fn-template-fallback.C`, `exit-fn-template-signature.C`,
     `exit-member-template-needs-remove.C` (also set_initializer on a
     static data member template specialization),
     `operator-templates-needs-remove.C`.
   Several of them also renamed or replaced whole declarations
   (redefine), which no planned operation does exactly; they need a new
   formulation, not only the operation. add_base: no test needed it alone
   (base-clause changes were part of whole-class replacements).
355. **One declaration, several declarators**: only the first
   init-declarator gets the decorators (`@d int a, b;` decorates `a`); for
   a member-declaration the fallback picks one entity. No diagnostic.
356. **Variables are decorated after their initializer**, so a decorator
   cannot see or change a variable before it is initialized; set_initializer
   will need a hook after `start_decl`.
357. **A redeclaration that adds nothing to its scope** is not found by
359. ~~**One declaration, several declarators**~~ Resolved on branch
   `set-body` (owner decision): a second declarator in a decorated
   declaration is an error ("a decorated declaration must declare a
   single entity; split it into separate declarations").
360. ~~**Variables are decorated after their initializer**~~ Resolved on
   branch `set-body`: they are decorated before it (set_initializer).
361. **A redeclaration that adds nothing to its scope** is not found by
   the fallback: `struct S; @d struct S;` and a decorated member
   redeclaration give "a decorator must be followed by a declaration".
   Namespace-scope function and variable redeclarations are found
   (init-declarator hook).
358. **The class-specifier is recognized lexically** (`cp_decorated_class_key`).
   A class-key reached through a macro expansion, `alignas`, or another
   decl-specifier before it makes the decorators run after the declaration
   (the class complete), so add_members there is "already complete".
328. **Open-class queries that need completeness throw** (`size_of`,
   `alignment_of`, `offset_of`, layout): a per-specialization decorator
   can use the template arguments instead. `function_body_of` and
   `body_tokens_of` work at the closing brace since set-body (the token
   range of a body is noted when it is cached); what needs a parsed body or
   default member initializer (`member_initializers_of`, the value of an
   NSDMI) waits for on_definition or on_finalize.
329. **Decorator macro attributes are applied after the declaration**
   (`cplus_decl_attributes` on the open entity): attributes that act only
   when a declaration is made (on an already used function) may not take
   effect. Linkage, ABI and layout attributes are tested and work
   (`remove-2`: visibility, section, used, weak, always_inline, noinline,
   abi_tag, packed, alignas, aligned, deprecated, maybe_unused,
   constructor, destructor).
330. **No rollback**: when a decorator fails, the members added by earlier
   decorators stay and the remaining decorators do not run.
331. **The 256-round limit** is per class and counts rounds, not
   metafunction calls: a round can be arbitrarily long.
332. **Function decorators run inside `start_function`'s context** after
   `push_to_top_level`; `has_definition` is true there although the body
   has not been parsed yet.
333. **Function template specializations** (decorators after the head)
   cannot change their signature (set_body changes the body, branch
   `set-body`);
   `decorated_operator_used` (operator expressions) has no test since
   `operator-templates.C` is skipped.
334. **Project files outside the GCC tree** still use the removed forms or
   add members after completion: `support/derive.hpp`,
   `support/token_injection.hpp`, `examples/mixin/mixin.hpp` (project
   repository) need porting to the open-entity model.
## add_base (2026-12-02)

335. **Members declared before an add_base keep their lookups.** A name
     found in another scope (or in an existing base) before the addition
     is not looked up again, also when the added base would hide it or
     make it ambiguous; access checks done before are not redone. Bodies,
     NSDMIs and default arguments are parsed at completion and see the
     base.
     `using type = long; struct S { type a; consteval { add_base(^^S, ^^HasType); } type b; };`:
     `a` is `long`, `b` is `HasType::type`.
336. **Lookups done before the addition still hold the old binfo of the
     class** (`BASELINK_ACCESS_BINFO`, deferred access checks): they see
     the old list of bases. Not seen to matter; the binfos of the
     existing bases are kept.
337. **A class template with a member consteval block is treated as
     having a dependent base**, whether or not the block adds one: names
     from the added base need `this->` or qualification in the template's
     own members, and `this->x` for a member that exists in no
     specialization is diagnosed at instantiation only.
338. **The initializer of an added base is used only by user-provided
     constructors.** A class with an implicit or defaulted default
     constructor, or with constructors inherited from another base, is an
     error at completion, also when that constructor is never used or
     would be deleted (declare it `= delete`). A class derived from the
     class does not use it either (for an added virtual base, the most
     derived class default-initializes it unless it names it).
339. **The initializer tokens are parsed once per constructor**, in the
     constructor's scope: an error in them is reported for each
     constructor, and a name that is a parameter of one constructor
     means that parameter there and something else (or nothing) in the
     others. Template parameter packs are not bound in class template
     specializations (as in M6, 111).
340. **A base description is a value with no queries** besides `==` and
     `display_string_of`: `type_of`, `is_virtual`, `is_public` ... do not
     look at it (`type_of` throws, `is_virtual` is false). It cannot be
     mangled (`sorry`, as declaration descriptions); `define_base` has no
     annotations option.
341. **add_base from a class decorator**: resolved; there are no
     prototypes since open-entity, the decorator runs on the open class and
     the base is added to it (plain class and class template,
     `add-base-spec-hooks.C`).
342. **add_base from an on_derived or on_class_completing metafunction
     of a class template specialization**: resolved; those run on the open
     specialization before it is completed (`add-base-spec-hooks.C`).

## std::meta::remove and std::meta::is_open (2026-12-02)

343. **Namespace-scope functions cannot be removed**: fixed in `remove-2`
     (by their own decorators at their first declaration). Friends declared
     in a class cannot be decorated and so cannot be removed.
344. **Using-declarations and inheriting constructors**: a member function
     that hid a function brought in by `using Base::f;` took its place in
     the overload set (`add_method` drops the using one); removing the
     member does not bring the using one back. `using` members themselves
     are not reflectable, so they cannot be removed.
345. **Equal annotations** whose reflections were copied (scalars;
     reflections kept in constexpr variables and used in a function body)
     are matched by value: the first equal one in `annotations_of` order
     of the entity goes, not necessarily the one reflected; equal
     annotations on two entities can be an error (deannotate, the former
     way out, was dropped in `remove-2`; the tested cases, `[[=2]]` and a
     class value on two variables, work).
     Annotations of base class relationships cannot be removed.
346. **Removed annotations and decorators**: decorators run on the entity
     itself (no prototypes), so an annotation removed by a decorator is
     removed from the entity; removals are recorded by value
     (`removed_annotations` in reflect.cc), so of two equal annotations the
     one removed is the first equal one in `annotations_of` order.
347. **Decorated members**: removing a member whose decorators queued
     on_finalize / on_definition work does not cancel it; that work runs
     with a reflection of the removed member.
348. **A removed nested class keeps its members' queued bodies**: the
     bodies of its member functions are still parsed at the end of the
     outermost class (harmless, they are not emitted unless used).
349. **Out-of-class definitions of a removed member function** get the
     ordinary "no declaration matches" error without a note about the
     removal; so do qualified names in contexts that do not go through
     `qualified_name_lookup_error`.
350. **Uses through other routes** are diagnosed only where they pass
     `splice`, an entity token or `mark_used`; a removed FIELD_DECL reached
     by other means (none is known) would not be.
351. **The note "'C' completed here"** comes from a map of completion
     locations filled for every class completed with `-ftoken-injection`
     (`cp_note_class_completion`: closing brace, point of instantiation);
     classes completed in other ways (modules) give "declared here".
352. **is_open on functions** is a plain "not defined yet" test; it does not
     say whether the function could still be removed (at namespace scope
     only its own decorators at its first declaration can, `remove-2`).
353. **Upstream `compare_reflections` compares annotations by the identity
     of the attribute's TREE_VALUE**, which `unshare_expr` copies when a
     reflection is a call argument: such a reflection may compare unequal
     to itself. Not changed (remove does its own matching).

## set_body and set_initializer (2026-12-02)

Branch `set-body` (IMPLEMENTATION_NOTES "set_body and set_initializer").

362. **set_body needs a definition at namespace scope**: a function only
   declared at namespace scope cannot get a body (members of a class being
   defined can). Lambda call operators are not supported.
363. ~~**set_initializer**: not for static data members with an in-class
   initializer (member decorators run after it is parsed), not for static
   data member template specializations, not for members of class template
   specializations, not for default arguments.~~ Resolved on branch
   `set-init-2`; what remains: 370-377.
364. **Specializations need the template's definition**: set_body on a
   specialization whose template is only declared is an error (the new
   body is parsed by `instantiate_body`, which is not reached without a
   pattern). A specialization instantiated before the decorator runs (an
   explicit instantiation or a use earlier than the one that runs the
   decorators) is frozen.
365. **Constructor specializations keep their mem-initializers only with
   `-ftoken-reflections`** (the template's tokens come from the token
   reflection tables); otherwise a new body without a ctor-initializer has
   none.
366. **member_initializers_of is empty before the body is parsed** (the
   mem-initializers are recorded by the parser); `body_tokens_of` finds the
   compound-statement of an unparsed body lexically.
367. **The initializer of a variable is scanned before its decorators
   run** with the NSDMI rules (`cp_parser_cache_defarg`): an initializer
   with a `<` followed by a comma is cut where GCC would cut a default
   member initializer.
368. **initializer_tokens_of** records the initializer of every variable
   (with `-ftoken-reflections`, a hash entry per variable). ~~Static data
   members initialized in the class are not recorded (throws).~~ Recorded
   since branch `set-init-2`.
369. **A decorator cannot read the value of the variable it decorates**
   (decorators run before the initializer) and `type_of` of an `auto`
   variable throws there.
## remove-2: namespace-scope remove, deannotate dropped, decorator macro attributes (2026-12-02)

370. **Only at the first declaration, only by its own decorators**: a
     namespace-scope function, variable or alias declared before (also
     an anticipated builtin such as `printf`, merged with its builtin
     declaration) cannot be removed, and nothing else can remove it.
     Removing a function in order to redeclare it differently therefore
     needs the decorator on its first declaration.
371. **Block-scope variables, block-scope function declarations, friends,
     namespace-scope classes, enumerations and namespaces cannot be
     removed** (`basic-remove.C` dropped its `@erase struct Gone { };`,
     `exit-variable-remove.C` its block-scope variable).
372. **A removed function's decorators still finish**: `define_outside`
     and `on_finalize` queued by them run, `on_finalize` with a
     reflection of the removed function; `declaration_tokens_of` of it
     still answers.
373. **The removed function's definition is still finished** (an empty
     body through `finish_function`): a `constexpr`/`auto` function gets
     the deduced type `void`, `[[gnu::constructor]]` and similar
     attributes written on it are dropped with it. Nothing is emitted.
374. ~~**Modules**: a binding that is a `BINDING_VECTOR` (imported or
     exported names) cannot be unbound~~ Resolved on branch modules-2:
     `cp_unbind_namespace_function` takes the declaration out of the
     current translation unit's slot of the binding vector (the name is
     also bound by an imported module); removal in a module interface,
     exported or not, is tested (`modules/tokseq-7`, `tokseq-9`). Only a
     hidden type of the same name still refuses.
375. **The DECL_UID test assumes duplicate_decls keeps the old entity**:
     any path that creates a fresh decl for a redeclaration and replaces
     the old one (none known) would make a redeclaration look like a
     first declaration.
376. **Hiding TYPE_FIELDS while macro attributes are applied to an open
     class** is a blanket workaround for handlers that check whether the
     class has members; a handler that needs the members (none known
     among those tested) would see none.
377. **`cp_deannotate_entity` has no caller** since deannotate was dropped
     and the open-entity pipeline stopped re-applying removals; kept as
     the brief asked.

## set_initializer: static data members, specializations, default arguments (2026-12-02)

Branch `set-init-2` (IMPLEMENTATION_NOTES "set_initializer: static data
members, specializations, default arguments").

430. ~~**Static data members without an in-class initializer** are still
   decorated after their member-declaration: set_initializer cannot add an
   in-class initializer to `@d static inline int x;` ("is not open").~~
   Resolved: an `inline` or `constexpr` static data member (or static
   data member template) declared without an initializer is decorated
   before its absent initializer and set_initializer gives it one. A
   non-inline `static int x;` stays not open ("declared in its class
   without 'inline', so an initializer belongs to its definition outside
   the class"); its decorated out-of-class definition `@d int S::x;` is
   decorated like a namespace-scope variable.
431. **Specializations are frozen once instantiated**: the initializer of a
   static data member of a class template specialization can be set until
   it is instantiated (a use as a constant earlier in the class, e.g. an
   array bound, instantiates it before the member decorators run); the
   NSDMI of a specialization only while the specialization is being
   instantiated (after `finish_struct_1`: "already parsed"), although GCC
   instantiates NSDMIs lazily. A static data member of a specialization
   whose template has no definition never uses the initializer that was
   set (nothing instantiates it).
388. **No per-specialization default arguments**: set_initializer on a
   parameter of a specialization (function template decorated after its
   template-head, member function of a class template specialization) is
   an error; the default arguments are the template's.
389. **Default arguments of a decorated function definition are parsed
   after `start_function`**, in the function's parameter scope (the
   decorators run there), not in the declarator; a lambda in such a default
   argument is created in that scope (it works in the tests, no
   difference was found). Default arguments of
   a decorated declaration are not part of it while its decorators run
   (they are added afterwards); the conflict with an earlier declaration is
   reported at the decorated declaration, without the "previous
   specification" note.
390. **initializer_tokens_of(p)** throws for a default argument that comes
   from an earlier declaration when the declaration being looked at is a
   definition (the tokens are recorded per parameter declaration and a
   definition replaces the parameters).
391. **Removing the initializer of a static data member template** decorated
   before its template-head does not diagnose a `constexpr` member without
   initializer at the template (the specializations do).
392. **parameters_of a function template** gives its pattern's parameters
   with `-fmetaclass` (needed by decorators before the template-head), an
   extension of P2996.
410. **A macro's record follows its evaluation**: the record carries the
   expansion, so what the evaluation did (`queue_injection`, `annotate`,
   `native_call` ...) is recorded first, one level deeper. Decorator and
   hook runs are recorded before they run.
411. **Nesting of add_members tokens**: an expansion inside the tokens of an
   `add_members` operation is one level below the decorator's run, the
   level of the operation records, not one more (the operation's tokens
   are parsed after the decorator's evaluation is over).
412. **queue_injection is recorded at the call**: if the evaluation fails
   later (not constant), the record stays although nothing is injected. A
   `define_outside` operation has a record with its tokens; the later parse
   in the namespace has none.
413. **The formatter does not parse**: `T{1}` or `S s {1};` after a name is
   taken for a block (new lines), `requires requires { ... }` too; only the
   tokens before `{` decide.
414. **Class definitions are printed at completion**: a change after that
   (a `set_body` on a member of a nested class, from a consteval block of
   the enclosing class, after the nested class is complete) is not shown.
415. **Annotations of a changed member**: when metaprogramming changed a
   member's annotations, every attribute-specifier that starts with `[[=`
   is left out of its tokens, so `[[=1, deprecated]]` also loses
   `deprecated`.
416. **Instantiated classes have no tokens**: their members are printed by
   GCC's declaration printer (no bodies, no initializers, substituted
   types); a member removed from an instantiation is listed at the end. A
   partial specialization's head is `template<...>`; a pattern's head has
   no default template arguments. The initializer of a base added with
   `add_base` is in the log only.
417. **Not shown in class definitions**: friends, `static_assert`,
   consteval blocks, compiler-generated members, attributes other than
   annotations (also those a decorator macro added: they are in the log).
378. **"Added" means another buffer**: a member is shown as added when the
   first token of its member-declaration is in a buffer of injected tokens
   other than the one the class was defined in. A member-declaration that
   starts in an expansion and ends after it is printed from the tokens the
   parser saw (both buffers). Classes made by `define_aggregate` have no
   member tokens and are printed only if something else touched them.
379. **Tree dump numbers moved**: two more lang dumps
   (`FIRST_ME_AUTO_NUMBERED_DUMP` 8), so `NNNt.original` and the other
   tree/IPA/RTL dumps are numbered two higher than on mainline GCC; scripts
   that name dump files by number need the new numbers (the testsuite
   matches them by glob).
432. **Decorators directly on parameters** are still not supported.
433. **has_definition sees only what was parsed so far**: a decorator cannot
   know that a definition outside the class follows (`static int y;` is
   false at the class's decorators even if `int S::y = 2;` comes later);
   the useful check is "not defined in the declaration". A class is not
   defined while it is being defined (its own decorators, its work queue).
   `has_definition` is in the token-injection part of `<meta>`
   (`-ftoken-injection`, implied by `-fmetaclass`).
434. **is_inline** is in the token-injection part of `<meta>`
   (`-ftoken-injection`); it reads GCC's `DECL_DECLARED_INLINE_P` (plus
   `DECL_DELETED_FN`), so it follows GCC's implicit marking of inline
   functions.
394. **Additions to a complete class**: the first conversion function of a
     class cannot be added (`find_member_slot`); a member whose name is
     already used by a member of another kind (a type and a static data
     member of one name) is not entered in the member vector; earlier
     lookups (overload sets cached in templates, `members_of` results) are
     not revisited; `members_of` lists the old members, then the new
     non-types, then the new types.
395. **Layout edits only while the class is open**: `add_base`, data
     members, virtual functions and special members can be added only by
     the class's own decorators, its work queue and consteval blocks in its
     body; afterwards they are errors (deferred completion, which allowed
     more until the first use, was dropped; branch `lazy-complete-full`).

393. **Decorators directly on parameters** are still not supported.

## Modules round 2 (2026-12-02)

435. **Removed members other than data members, still referenced outside
     the body of a consteval block** (a static member initialized with
     `^^f` before `remove(^^f)`, a removed typedef named in a constant of
     the class) cannot be written to a CMI: removed data members are
     written by value, but functions, types and templates cannot be, and
     the importer fails with "failed to read compiled module cluster:
     Bad file data". Not tested beyond the consteval-block and hook
     cases.
436. **Removal is not streamed**: `removed_entities` stays in the
     exporting translation unit. In an importer a reflection of a removed
     data member (written by value) is an ordinary declaration: a splice
     of it is not "'C::m' was removed from 'C'", and the lookup notes
     "removed here" do not appear for imported classes.
437. **Streamed decorator entries have the location of the class**
     (on_derived, on_instantiation, decorators after the template-head,
     decorated members of templates read from a CMI): diagnostics from
     them point at the class, not at the decorator.
438. **Bodies of consteval blocks are not in the CMI** (outside
     templates). Nothing needs them; a tool that reads the CMI sees a
     declaration without a definition.
439. **Recognition of module and import declarations in injected tokens
     is lexical** (the P1857 start-of-line rule at every start of a
     declaration or statement): a label named `module` (`module: ;`) or a
     declaration `import x;` where `import` names a type is rejected in
     injected tokens, as it would be at the start of a source line. A
     module directive at the start of a line inside the arguments of a
     macro call (`m!(` newline `import x;` `)`) is still seen by the
     preprocessor (only token sequence literals switch the recognition
     off): the tokens are rejected when injected, but `import "h.h";`
     there has already been processed by the preprocessor (the header
     unit loaded, or "unknown compiled module interface").
440. **Native macro libraries of modules** (`require_native_library`):
     loaded when the CMI is read, also if the importer never calls a
     native macro (about 1 ms; a missing library is an error then); no
     version or hash check (any file with the name is loaded); invisible
     to dependency scanning (P1689); the interface's own compile searches
     only `-fnative-macro-path=`; the names for Darwin and Windows
     (`lib<name>.dylib`, `<name>.dll`) are not tested; the error is
     located at the module ("In module m, imported at ..."), not at the
     import-declaration.
441. **The support library as a named module** (`ti.cppm`, global module
     fragment with the standard headers, the library in
     `export extern "C++" { }`): macros are not exported by a named
     module, so importers also include a generated `ti_macros.h`; and an
     importer must `#include <meta>` (or otherwise make `std::meta` and
     `std::vector` visible): user code and the macros name `std::meta`,
     and the reflection builtins look up `std::vector` by name at the
     point of evaluation ("couldn't look up 'std::vector'", reflect.cc,
     upstream behaviour: names reachable only through a module's global
     module fragment are not visible). The run-time mode
     (`TOKEN_INJECTION_RUNTIME`) is selected by a macro and needs a second
     module built with it. The header unit (`import "token_injection.hpp";`)
     has none of these limits.
442. **Upstream: standard headers included after importing a module whose
     global module fragment has them** (`import ti;` then `#include
     <format>`, `<unordered_set>`) trip the checking assertion in
     `transfer_defining_module` (`imported_temploid_friends`, module.cc)
     for a friend template of `<format>`; release builds do not check and
     compile it. Workaround: include the standard headers before the
     import. Not a token-injection issue.
443. **Variable templates with decorators after the template-head** in a
     module do not run their decorators in an importer (their
     registration, `decorated_templates`, is streamed only with the
     definition of a function template), nor does a function template
     with such decorators that is only declared in the module. 257 is
     otherwise fixed for the decorator tables; `lazy_injected_bodies` (M6)
     is still not streamed, but a class template whose consteval block
     injects member functions worked in the importer (`tokseq-3`).
444. **set_body / set_initializer pending for a specialization that the
     module does not instantiate** (`set_body(^^f<int>, ...)` in a
     consteval block of a module interface, kind 4 of `set_body`;
     `set_body_pending`, and the pending initializers of variable template
     specializations) are translation-unit-private: an importer that
     instantiates the specialization gets the template's body. What runs
     in the importer (decorators after the template-head, decorators of
     members of class templates, which now cross the CMI) sets the body
     there and works. `function_body_of`, `body_tokens_of` and
     `initializer_tokens_of` of imported entities throw ("function has no
     body written in this translation unit", "the initializer is not
     recorded"), as 256 says for the X1 tables.

## Who may change a declaration: own-decorator rule, replace, discard (2026-12-02)

Branch `own-decorator`; IMPLEMENTATION_NOTES "Who may change a
declaration".

445. **(Resolved in part: see "Replace at instantiation" below.)**
     **No replace or discard per specialization**: decorators after a
     template-head and member decorators of a class template run on each
     specialization while it is instantiated; `replace` and `discard` there
     are errors ("is only a result of a decorator of the declaration
     itself, not of a hook or of a decorator that runs on a
     specialization"). Per-specialization differences are written in the
     replacement of the template (a decorator before the template-head),
     e.g. as an explicit specialization.
446. **Hooks of decorator macros are not transferred by replace**: the
     `define_outside`, `on_finalize` and `on_definition` that a decorator
     macro queued before a function decorator returned `replace` are
     dropped with the old declaration; only those of function decorators
     go to the new entity.
447. **ICE after a rejected addition of a constructor or destructor to a
     complete class**: the error is given, but defining the implicit
     default constructor of that class afterwards (`C c;`) ends in an ICE
     in `adjust_clone_args`: `cp_finish_complete_class_addition` reverses
     the chain of what was added, which separates a constructor declared
     lazily during the addition from its clones. Only after an error.
     **Fixed** on `added-linkage`: the function and the clones that follow
     it are moved as one unit (`token-injection/complete-class-add-neg.C`
     now defines `C c;`).
448. *Fixed (adversarial round 1, rule 10: -finjection-depth=).* **No
     round limit for discard**: a discard whose chained
     `define_outside` declares the entity again with the same discarding
     decorator loops in `cp_fin_drain` (replace has the 256 limit).
449. *Fixed (adversarial round 1, rule 13): members_of and the queries
     built on it no longer list a discarded member.* **A discarded member
     of a complete class was still listed by `members_of`** (it stays in `TYPE_FIELDS`, the layout being done);
     only its name is unbound. A splice of its reflection is an error.
450. **Initializers of replaced variables**: a replaced static data
     member's in-class initializer is skipped without being parsed; a
     replaced namespace-scope variable's initializer is parsed (and errors
     in it are reported) but not run.
451. *Changed (adversarial round 1, rule 13): a discarded entity still
     exists; a reflection of it may be spliced and used as an entity token
     after the last step too.  A replaced entity's reflection gives errors
     for every query but display_string_of.* **Reflections of a discarded
     entity**: what was generated while the
     entity was processed keeps referring to it; a reflection kept and
     spliced (or used as an entity token) after the last step is an error
     ("'X' was removed"), although the entity still exists. Queries on such
     a reflection still answer.
452. **Modules: a discarded member of a class is found again by importers**:
     the discard of a member of a complete class takes it out of the
     class's member vector only (it stays in `TYPE_FIELDS`), and the
     importer rebuilds the member vector from the fields, so `t.gone` in an
     importer finds it (`modules/tokseq-3`, `tokseq-5`). Namespace-scope
     discards are not affected (`tokseq-7`, `tokseq-8`). Fix: stream the
     unbinding (a flag on the member, skipped when the member vector is
     built).

## Module reflection and add_module_export (2026-12-02)

480. **A module reflection has a name, nothing else**: the first version
     offers the name, `is_module_partition` and equality. `members_of` of a
     module, the imports of a module, the module of an entity, and
     `parent_of` (partition to primary) throw. The handle is the flat name,
     so a reflection made in one translation unit and read from a CMI in
     another means "the module of that name" there.
481. **Exposure is not checked by add_module_export**: it checks linkage
     only (internal, none). An exported entity whose declaration exposes a
     TU-local entity is diagnosed, if at all, by the module writer at the
     end of the translation unit, not as an exception.
482. **Instantiations made before add_module_export** of a template keep
     the `DECL_MODULE_EXPORT_P` they copied from the template when they
     were made (pt.cc). Specializations are not in namespace bindings, so
     no effect was seen (`Box<int>` used in the importer works), but it was
     not looked into further.
483. **An entity attached to this module cannot be exported into another
     namespace** (no source spelling: `export using` of a module-linkage
     entity is ill-formed); it throws. A module-linkage entity declared in
     another unit of the module (a partition imported here) throws as well.
484. **The check against imported bindings** that
     `finish_nonmember_using_decl` makes before inserting (a conflicting
     declaration of the same name bound by an imported module) is not made
     by `module_export_using_decl`; a conflict in the current slot is still
     diagnosed (as an error, not an exception).
485. **Decorators on namespaces**: only results that make sense for a
     namespace were tried (`keep`); `add_members`, `on_class_completing`
     and the like on a namespace are not diagnosed specially. A reopened
     namespace is found by looking up the written name after the
     definition.
486. **add_module_export of a module reflection obtained from a CMI** for
     a module that this translation unit does not import directly throws
     "not imported directly"; one that names a partition of another module
     throws "is a partition of another module", decided by the name's
     prefix when the partition is not loaded.
487. **reflect_module! spells the name through display_string_of and
     tokenize**: a component that is an alternative token (`not`, `and`,
     ...) or a keyword is "not a module name" (they cannot be module-name
     components in an import-declaration either).
488. **Header units**: `reflect_module` refuses a header unit, so `export
     import "h.h";` cannot be written with add_module_export; in a header
     unit itself add_module_export throws (not a module interface unit).
489. **The private module fragment** is not implemented upstream ("sorry");
     add_module_export there was not considered.
## Macros in templates, round 3 (2026-12-02)

Rules: IMPLEMENTATION_NOTES "Macros in templates (round 3)". Items
superseded by this round: 47 (in part: a dependent qualifier `P::m!()`
works now; template-ids are still not recognized), 104 (the macro is
looked up at the instantiation as of the definition point), 109 (every
call in a template now runs once per instantiation), 183 (names in a
region are looked up as of the start of the region; ADL at the
instantiation), 184 (a macro declared after the template is detected by
the lookup mark, also through other expansions), 186 (resolved in blocks).

500. **A region read from a module is not limited to its definition
     point.** The lookup mark is a position in the defining translation
     unit and is not streamed; an importer parses the region with the
     names it can see then: the importer's own declarations, and
     declarations of the module made after the template
     (`modules/tokseq-10`: `late(int)` is chosen). Names of the module
     that are not exported are found (GCC's instantiation context of the
     defining module), so exported names, names with module linkage and
     macros of the module, exported or not, work.
501. **ADL at the instantiation for every call** in a region, also for
     calls that did not depend on a template parameter (it cannot be told
     after the fact). Accepted deviation.
502. **Default arguments and other properties added by a redeclaration
     after the region start are seen** (the entity is the same).
     Tolerated.
503. **Specializations declared after the region start are used** (lookup
     does not filter explicit or partial specializations); for
     hand-written code this would be ill-formed, no diagnostic required.
504. **Dependent bases, `typename` and `template`.** A region is parsed
     with the template arguments known for macro calls only; elsewhere it
     is template code, but unqualified names are not looked up in
     dependent bases and `typename`/`template` are not required. Accepted
     (not emulated).
505. **Implicit captures of a lambda with a region are taken from its
     tokens**: a name that the region declares again, or that names
     something else in the expansion, is captured needlessly; a name that
     only the expansion of a macro produces is not captured (write it in
     the capture list).
506. **Expansion statements in non-template functions**: a macro call
     there that does not depend on the loop variable is expanded at once
     (the body is not a template in the sense of rule R1).
507. **Operator macros with operands that do not depend on a template
     parameter, outside of a block of a template** (a default argument, a
     default member initializer, ...): expanded at the definition. An
     operator expression has no lexical marker; only the selection tells,
     and in those positions the expansion is not deferred.
508. **Mangling of `[: M :]!(...)` waiting in a signature** does not
     include `M`: two such calls that differ only in `M` mangle alike.
509. **`[: M :]!` without brackets is not a call**, unlike `name!`.
510. **One parameter list is one declaration**: a receiver macro and a
     plain macro with the same parameter types (after dropping `this`)
     are the same function and cannot both be declared; the second is a
     redeclaration. Diagnostics of a declaration written in the new
     syntax point at the rewritten declaration
     (`decltype(auto) name(...) = default`, carrying the internal `macro `
     attribute since 2026-12-04).
511. Resolved 2026-12-04: `std::meta::macro_expr` is removed; the form is
     an argument of the internal attribute `macro `, which cannot be
     written in source.
512. **A dependent class qualifier outside of an expression**
     (`P::m!()` in a decl-specifier-seq of a declaration in a template,
     outside of a block) is an error: no expression can wait there.
513. **Diagnostics of a waiting call are given once per instantiation**;
     a template that is not instantiated gets none, also for errors that
     do not depend on a template argument (a misspelled macro name).

## Specializations of decorated templates (2026-12-02)

520. *Fixed (user decision, adversarial round 1 branch): the member
     decorators of a class instantiated by the declarator of an explicit
     specialization wait for the end of that declaration and do not run on
     the specialized member (`decorators/explicit-spec-member.C`; static
     data members too; member classes cannot be decorated).* **An explicit
     specialization of a member of a class template**
     (`template <> int S<char>::m() { ... }`) is not an independent entity:
     the decorators written on the member in the class template run on
     `S<char>::m` when `S<char>` is implicitly instantiated (which declaring
     the specialization requires); the explicit specialization only gives
     the definition. The independence rule (user decision 续三十一) is
     implemented for explicit specializations of class, function and
     variable templates, and of member templates
     (`template <> template <> int Q<int>::h<char>(char)`: h's decorators
     do not run for it).
521. **replace and discard from the decorators of an explicit
     specialization** are refused by the existing checks ("cannot replace
     'A<long>': its declaration cannot be discarded here", "'discard':
     'A<short>' cannot be unbound from its scope"); an ordinary class or
     function could be replaced or discarded.
522. **A class template decorated only before its template-head, imported
     from a module**: whether it was decorated is not streamed (only its
     on_instantiation metafunctions and its decorators after the
     template-head are), so a partial specialization of it in the importer
     is not refused.
523. **A range-for over `annotations_of(^^X)` in a consteval function**
     sees the annotations X had when the function was defined, not those
     added since (an indexed loop over a local copy,
     `auto v = annotations_of(^^X);`, sees the current ones). Found while
     writing `decorators/explicit-spec.C`; not investigated.

## Replace at instantiation (2026-12-02)

Rules: IMPLEMENTATION_NOTES "Replace at instantiation". Item 445 is
resolved in part: a member decorator of a class template may now return
`replace` and `discard`, and a decorator after the template-head or an
`on_instantiation` metafunction may replace the specialization; a
per-specialization decorator of a function or variable template still
cannot (by design, 续三十一), and a specialization cannot be discarded.

540. **By design (user, 2026-12-02), not a limitation: the template's
     class is instantiated before a hook can replace it.** The hook sees the specialization as the template defines it,
     so that class must be valid for those arguments: `Box<void>` with a
     member `T v;` is an error even if the hook would replace it. Side
     effects of that instantiation stay: what consteval blocks of the
     template injected into namespaces, specializations it instantiated,
     what the member decorators did outside the class. (An earlier hook
     kind that runs before the members are made would remove this; not
     designed.)
541. **Member function bodies of a replacement are checked at first use**,
     not when the specialization is instantiated (the brief said so; the
     earlier decision on lazy bodies of injected members, 2026-12-01,
     applies to all tokens parsed at an instantiation).
542. **Consteval blocks of class templates are not limited by the lookup
     mark**: tokens they inject at an instantiation (M6) look up names at
     the instantiation, unlike tokens of decorators and hooks. The late
     pass and the lazy bodies of an instantiation of a decorated template
     use the template's mark also for members a consteval block of it
     injected.
543. **Modules.** In an importer the lookup mark of a module's template is
     not known (not streamed, as item 500): the tokens find the importer's
     declarations and the module's declarations after the template. An
     importer that does not include `<meta>` gets "couldn't look up
     'std::vector'" when a metafunction calls a `std::meta` function that
     returns a vector (the reflection library looks the class up by name);
     `std::meta::decorator_result` itself is now taken from the
     metafunction's return type.
544. **The point of the lookup mark is the latest registration**: a
     template with only member decorators gets the mark at its last
     decorated member, not at its closing brace (no namespace-scope
     declaration can come between, except what a consteval block of the
     class injects into a namespace).
545. **`on_class_completing` queued before a replace is dropped**, also
     one queued by an earlier hook of the class itself (only the work of
     old members would have to be); return it with the `replace` to apply
     it to the new definition.
546. **Reflections of members of the replaced definition**: a hook that
     kept a reflection of a member of the template's class and splices it
     after the replace gets "'x' was removed" (the members are recorded as
     removed, KNOWN_ISSUES 451).
547. **Decorator macros in the tokens of a replaced specialization** are
     not supported ("decorator macros are not supported in the replacement
     of a specialization"); in a replacing member they are ordinary member
     decorators.
548. **`members_of` during the hooks after a replace** shows the new
     members; nested classes of the old definition stay as removed types
     (a reflection of one kept from before the replace refers to a class
     that is no longer a member).

## Adversarial round 1: rules (2026-12-02)

560. *Resolved (user, 2026-12-03): rule 6 is replaced by rules 6a-6c, see
     IMPLEMENTATION_NOTES "Adversarial round 1: rules".* **Rule 6 of
     adversarial round 1 was implemented in part** (question for the user). The rule says only the decorators of the first
     declaration that is also the definition change the entity. Enforced:
     discard only at the first declaration; set_initializer not on an
     `extern` declaration without an initializer (bug 5); replace only at
     the first declaration (as before). Not enforced, because tested
     features rely on it: set_body / set_initializer from the decorators
     of a definition that follows a declaration (`struct S { int out(int);
     }; @logged int S::out(int x) { ... }` in `set-body-wrap.C`, constructors
     in `set-body-ctor.C`, out-of-class static data member definitions in
     `set-initializer-static.C`, `int f1(); @sb int f1() { ... }`); default
     arguments added by the decorator of a later declaration
     (`set-default-argument.C`); replace of a first declaration that is not
     a definition (`@to_long int decl_only (int);` in `replace-function.C`);
     class-level additions to a class defined after a forward declaration
     (`neg-forms.C`). Which of these should become errors is a design
     decision.
561. *Resolved (user, 2026-12-03, rule 6b: set_body supplies the definition
     of a declaration that has none; rule 6a: replace of a first
     declaration without a body is valid).* **Members declared in their
     class without a definition**: set_body on
     them (it defines them in the class) and replace of them, also of a
     pure virtual function, are accepted (they are the first declaration);
     part of the question of 560.
562. **Symbols named before a discard from other entities that mention
     the discarded class**: a function taking the discarded class as a
     parameter, a template specialization with it as argument, a guard
     variable or a typeinfo name that was mangled before the discard keeps
     its name; the same declaration for the class declared later with the
     same name then has the same symbol name. Only what belongs to the
     discarded entity (itself, members, vtable, typeinfo object, local
     statics, specializations of a discarded template) is renamed.
563. **define_outside of a block-scope entity drained elsewhere**: when
     the work of a local declaration runs while the parser is not in its
     block (a member function of a local class, whose body is parsed at
     the end of its class), the define_outside is parsed at namespace scope
     as before.
564. *Resolved (user, 2026-12-03): hidden friends are on the allow-list.*
     **Rule 9 of adversarial round 1 and friend declarations** (question
     for the user): the allow-list of what may be added to a complete
     class does not name friend declarations, but they stay allowed: the
     support library's `ti::hashable` and `ti::formattable`
     (`support/derive.hpp`) add hidden friends to complete class template
     specializations, and `token-injection/complete-class-add-friends.C`,
     `complete-class-add-finalize.C`, `complete-class-add-members.C` test
     it. Refusing them is a design decision.
565. **KNOWN_ISSUES 520, class instantiated earlier**: when `S<char>` was
     instantiated before `template <> int S<char>::m () { ... }` is
     declared (e.g. `S<char> obj;` first, which C++ allows as long as `m`
     is not used), the member decorators of `m` have already run on it;
     only an explicit specialization whose own declaration instantiates
     the class is kept out of their reach.

460. **A tagged nested type inside another class's layout**: an added
     nested class or enumeration carries its content tag, but a class
     that has it as a non-static data member (or a base, or a template
     argument of one) does not inherit the tag, so two translation units
     whose `S::Node` differ silently disagree on that class: an ODR
     violation, no diagnostic required (the known hole of ABI tags;
     `-Wabi-tag` warns about it, off by default). IMPLEMENTATION_NOTES,
     "Symbol names of added members".
461. **Content tags that another compiler cannot reproduce**: numeric and
     character literals are hashed by value and type, not spelling;
     imaginary and `__float128` literals, GNU keyword spellings, entity
     tokens with unsettled reflection manglings (annotations, whose index
     is translation-unit-order dependent, token sequences, data member
     specifications, structured bindings) and value tokens other than
     integers, floating values, class values and reflections are hashed
     in GCC-specific forms. The list is in IMPLEMENTATION_NOTES,
     "Specification of the hash".
462. **A member whose symbol name was computed before its
     member-declaration ended** keeps the untagged name (the tag is
     attached at the end of the member-declaration, or at the closing
     brace of a nested class); nothing in the tests does this, and no
     diagnostic is given if something does.
463. **Local classes are not tagged**: a class local to an inline
     function has no linkage, but its member functions are emitted
     COMDAT under names that contain the function; members added to it
     differently in two translation units are an ODR violation as before.
464. **Explicit instantiation does not emit members injected while the
     specialization is instantiated** (a consteval block of a class
     template): they are not template instantiations
     (`do_type_instantiation` skips them); a use emits them. Found while
     testing the content tags; not caused by them.
465. **`static inline` data members injected while a class template is
     instantiated** are rejected ("'inline' specifier invalid for variable
     'count' declared at block scope"): the tokens are parsed in the
     context of the consteval block. Found while testing the content tags;
     not caused by them.
466. **One tag per member-declaration**: `static int a = 1, b = 2;` added
     gives `a` and `b` the tag of the whole member-declaration, so changing
     `b`'s initializer changes `a`'s symbol name too.

## Interpolation takes no plain values (2026-12-04)

467. **Files outside the GCC tree still use the old forms** (not edited, by
     instruction): plain values `\(v.size())`, `\(42)`, and `[: \(m) :]`,
     `^^\(f)` meaning the pre-2026-12-04 special cases. Listed in the
     report of that change.
468. **A splice used as a template argument needs parentheses**
     (`get<(\(reflect_constant(i)))>()`), as C++26 requires for
     `[: r :]`; `get<\(...)>` is an error now that the token is a splice.
469. **`std::source_location` cannot be interpolated**: it is not a
     structural type, so `reflect_constant` rejects it; pass
     `file_name()` / `line()` separately.
