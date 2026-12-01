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

26. **A consteval block in a template cannot inject** (planned: M6). GCC
    defers every consteval block lexically inside a template to
    instantiation, non-dependent ones and those in non-template members of
    class templates included. If such a block queues anything:
    `sorry, unimplemented: token injection from a 'consteval' block in a
    template`, and the queue is discarded.
    `template <class T> struct M { consteval { queue_injection (^^{ int m; }); } }; M<int> m;`
    Test: `inject-template-sorry.C`.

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

50. **`immediate_injection` in a template** is `sorry, unimplemented`
    ("during template instantiation"): at instantiation there is no parser
    position to inject at.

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


## M7: receiver form

61. **A second copy of the main token buffer** is kept for the whole
    compilation under `-fproc-macro` (and one of every injected buffer),
    never freed. Not measured; branch `x1-token-reflections` reports about
    11 MB for a small TU with the same idea.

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
    44); `stringize` of such a receiver prints the rewritten form. Not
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
    `--`, postfix `++`/`--`, subscript. NOT: `operator()`, `operator->`,
    `->*` via the member-pointer path, the comma operator, operators
    reached through fold-expressions or range-for desugaring, `new` /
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
    path that does not arm or clear the slot (comma operator, fold
    expression) would hand its annotated operator to the outer
    expression. Not observed.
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

101. **A deferred statement macro cannot declare names for the rest of
    the template.** `template <class T> int f(T t) { t.decl!(k); return
    k; }`: `k` is looked up when the template is parsed, before the
    macro can run, and is an error there. In non-template code (and in
    a template with a receiver that is not type-dependent) the same
    macro declares `k` for the following statements. Cannot be deferred:
    the rest of the template body would have to stay unparsed too.
102. **A deferred macro call is one expression or one run of whole
    statements.** With a type-dependent receiver `t.ty!() x = 3;` (the
    expansion is the start of a statement) and `return t.half!() 1;`
    (the expansion is part of an expression) are errors; with a
    receiver that is not dependent both work, because the tokens are
    pasted in place. Cannot be deferred for the same reason as 101.
103. **Checks done on the template definition do not see a deferred
    expansion**: a constexpr function template whose only `return` comes
    from a deferred statement macro is an error ("no return statement
    in 'constexpr' function"), a non-constexpr one gets the
    -Wreturn-type warning.
104. **The raw-token macro of the enclosing scopes is looked up at the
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
109. **A deferred macro runs once per instantiation**, not once per
    call in the source; a macro with side effects (`queue_injection`,
    counters) sees the difference.
110. **`goto` labels in a deferred statement expansion** were not
    tried. `break`, `continue` and `case` work (the parser's loop and
    switch state of the call is recorded).
