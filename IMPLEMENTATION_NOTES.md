# Token injection: implementation notes

Experimental implementation of token sequences on GCC trunk. The target was
P3294R2 when the work started and became P4380R1 "Token Sequence Injection"
during milestone M1. This file records where the papers are unclear, where
this implementation differs from them, and why. Problems that are known and
not fixed are in `KNOWN_ISSUES.md`.

Flag: `-ftoken-injection`. It implies `-freflection` (so it needs
`-std=c++26`) and defines `__cpp_impl_token_injection=202410L`.

## M1: token sequences as values

### What exists

| Construct | Status |
|---|---|
| `^^{ ... }` | token sequence literal, type `std::meta::info` |
| `\(e)` | the P4380R1 interpolator, see below |
| `\id(e, ...)`, `\tokens(e)` | P3294R2 spellings, kept as aliases |
| `std::meta::id(pieces...)` | one identifier token (`<meta>`, calls `__builtin_token_id`) |
| `std::meta::str_lit(pieces...)` | one string literal token (`<meta>`, calls `__builtin_token_str_lit`) |
| `__builtin_token_concat(a, b)` | concatenation of two sequences |
| `==`, `!=` | token-wise comparison |
| `__report_tokens(e)` | consteval builtin, prints `note: token sequence: ...` at the call |
| `display_string_of(e)` | `^^{ ... }` |

### Differences from P4380R1

1. **Type model.** P4380R1 makes the literal a `std::meta::token_sequence`
   (a range of `std::meta::token`). Here a token sequence is still a
   `std::meta::info`: a reflection of the new kind `REFLECT_TOKENS`. A single
   token (`id`, `str_lit`) is a one-token sequence of type `info`. All existing
   `<meta>` queries on such a value answer as for something that is not a
   type, variable, function, and so on.
2. **No `+` / `+=`.** `info` is not a class type, so the operators cannot be
   written in the library, and they were not added to the core language.
   Concatenation is `__builtin_token_concat (a, b)` or `^^{ \(a) \(b) }`.
3. **`$e` / `${e}`** are not implemented.
4. **`std::meta::id` and `str_lit` return `info`**, not `token`.

### `\(e)`

`e` is an assignment-expression (`\(a, b)` is an error, write `\((a, b))`).
It is parsed where the literal is written, with ordinary lookup, and
evaluated each time the literal is constant-evaluated. A literal with at
least one interpolator is therefore not a constant by itself; inside a
consteval function it may use parameters and local variables.

The kind of token is decided in two steps.

- From the type of `e`, where the literal is written (after substitution in
  a template):
  - a string literal, or a class type with `size()` and `data()` (the rule
    `static_assert` uses for its message): **one string literal token**.
    Only `char` and `char8_t` strings.
  - an arithmetic or enumeration type: **one token holding the value**.
  - `std::meta::info`: decided by the value, below.
  - anything else (pointers, `nullptr`, other classes): error.
- From the value, for `info`:
  - a token sequence: **its tokens are inserted in place**;
  - any other reflection, the null reflection included: **one token holding
    the reflection**.

Open points in the paper, and what was chosen:

- *What is a value token?* P4380R1 says the token means the value and is not
  a literal spelling. Here an integer or floating value becomes the same
  token a literal of that type and value would be (`CPP_NUMBER`, or a
  character token for character types), so `^^{ \(42) } == ^^{ 42 }` and
  `^^{ \('c') } == ^^{ 'c' }`. `bool` and enumeration values are number
  tokens carrying a constant of that type: `^^{ \(true) } != ^^{ true }`
  (the right side is a keyword) and `^^{ \(e1) } != ^^{ 1 }`.
- *Strings.* A string value becomes an ordinary string literal token whose
  spelling is rebuilt with escapes (octal for non-printable bytes), so that
  it re-parses to the same contents. `^^{ \("hi"sv) } == ^^{ "hi" }`. It is
  an ordinary literal token, so it concatenates with a neighbouring string
  literal when the sequence is parsed.
- *Reflections.* `\(^^int)` is one token carrying the reflection
  (`CPP_PREPARSED_EXPR` holding the `REFLECT_EXPR`); it differs from the
  keyword token `int`. M1 only stores it. Giving it the meaning "the type
  int" when a sequence is parsed is M2 work: today the parser would read the
  token as an expression of type `info`, which is the P3294R2 meaning and is
  why `[:\(type):]` already works.
- *Nested literals.* The papers do not say which literal owns an
  interpolator in `^^{ a ^^{ \(x) } }`. Here the inner `^^{ ... }` is plain
  tokens of the outer literal and every interpolator belongs to the
  outermost literal. There is no way to write an interpolator that is left
  for the inner literal.

### `\id(...)` and `\tokens(e)` (P3294R2)

Kept because they were implemented before the change of target.
`\id(a, b, ...)` makes one identifier from strings and integers; the first
argument must be a string. `\tokens(e)` is `\(e)` that insists on a token
sequence. P3294R2's `\(e)` with an `info` meant "a token with that value";
that still holds except that a token-sequence value is now spliced.

The project plan restricted the string arguments of `\id` to
`std::string_view`. This implementation takes string literals and any class
with `size()`/`data()` (`std::string` too); `const char *` is rejected.

### `std::meta::id`, `std::meta::str_lit`

Function templates in `<meta>` (under `#ifdef __cpp_impl_token_injection`)
that forward to varargs front-end builtins. Pieces are strings and integers,
printed in decimal. For `id` the first piece must be a string and the result
must be a valid identifier that is not a keyword: letters, digits, `_`, and
bytes above 0x7f, which are not checked further. Whether `id("int")` should
give the keyword is not stated in the paper; it is an error here. Errors are
reported at the builtin call inside `<meta>`, with the user's call in the
"in 'constexpr' expansion of" line.

`metafunction_p` had to learn that a not yet instantiated specialization of
a *defined* `std::meta` template is not a compiler-implemented metafunction.

### Equality

Two sequences are equal when they have the same number of tokens and each
pair has the same kind and the same value: identifiers and keywords by
identity, strings by spelling, numbers by type and value, reflections by
`==` on `info`. Whitespace, comments and locations are ignored. The paper
is unsure whether `==` should exist at all; it is used for all the tests.

Consequences of how GCC lexes:

- **The spelling of numbers is lost.** The C++ front end converts a number
  token to a constant in the lexer. `^^{ 0x10 } == ^^{ 16 }`, and
  `__report_tokens` prints `16`. `1` and `1u` and `1.0` differ (types).
- **Adjacent string literals are not concatenated when captured.** The paper
  takes tokens from translation phase 7, after concatenation. GCC's C++
  lexer keeps each string token with its source spelling and concatenates
  when a string-literal is parsed. So `^^{ "abc" "def" } != ^^{ "abcdef" }`,
  and two sequences that end and start with a string will be joined when the
  result is parsed, which the paper says must not happen across sequences.
- Strings compare by spelling: `^^{ "a" } != ^^{ R"(a)" }`,
  `^^{ "\x41" } != ^^{ "A" }`.
- Digraphs and alternative tokens compare equal to the primary spelling
  only if libcpp gives them the same token kind (it does; the spelling flag
  is ignored).

### Lexing

- `^^{` is the two tokens `^^` and `{`; whitespace between them is allowed.
  No existing grammar accepted `^^` followed by `{`.
- Only braces are counted. The literal ends at the first unmatched `}`.
- The backslash never used to reach the C++ parser: `c_lex_with_flags`
  (`gcc/c-family/c-lex.cc`) reported "stray '\\' in program" and dropped it.
  With the flag it is returned as a `CPP_OTHER` token. The C++ lexer
  (`cp_lexer_get_preprocessor_token`) counts braces after a `^^ {` and
  reports the old error for a backslash outside of a literal, so the parser
  only ever sees `CPP_OTHER` inside one. libcpp is unchanged.
- Because the preprocessor runs first: a macro named `id` or `tokens` is
  expanded after the backslash; `\u`, `\U`, `\N` start a universal character
  name in libcpp and cannot begin an interpolator name; macros inside the
  literal are expanded (as the paper wants).
- Member function bodies, default arguments and default member initializers
  in a class are first saved as tokens by scanners that balance parentheses.
  `cp_parser_cache_group` and `cp_parser_cache_defarg` now skip over a
  token sequence literal.

### Representation

- `TOKEN_SEQ` (`tcc_exceptional`): owns a GC-allocated `vec<cp_token, va_gc>`
  holding copies of the tokens. Never modified after it is built, and never
  pointing into the lexer's buffer, which is freed at the end of parsing and
  whose tokens the parser rewrites in place. Size and i-th token are
  `TOKEN_SEQ_TOKENS (seq)->length ()` and `(*TOKEN_SEQ_TOKENS (seq))[i]`.
- A sequence value is `REFLECT_EXPR` with kind `REFLECT_TOKENS` and that node
  as handle.
- A literal with interpolators is `TOKEN_SEQ_EXPR` (`tcc_expression`):
  operand 0 is the `TOKEN_SEQ` in which each interpolator is one `CPP_OTHER`
  placeholder (the backslash token), operand 1 a `TREE_LIST` with one node
  per placeholder (kind in `TREE_PURPOSE`, checked operand in `TREE_VALUE`).
  The operands are ordinary trees so that `copy_fn` remaps function
  parameters in them; they must sit in `TREE_VALUE`s because generic tree
  walkers skip `TREE_PURPOSE`.
- Constant evaluation (`cxx_eval_token_seq_expr`, in `parser.cc` because
  `cp_token` is private to it) builds a new `TOKEN_SEQ` each time.
- In a template the operands are kept unchecked; `tsubst_expr` substitutes
  them and calls `finish_token_seq_expr` again. The tokens themselves are
  never substituted into.
- Mangling a token sequence and streaming one to a module are `sorry`.

## M3: queued injection

Branch `m3-queue-injection`, built on M1 (`b468bddbc67`) in parallel with M2.
The M2 type model (`std::meta::token`, `std::meta::token_sequence`) is not in
this tree: a token sequence is still a `std::meta::info`.

### What exists

| Construct | Status |
|---|---|
| `std::meta::queue_injection(seq)` | queues `seq` for injection into the context of the enclosing consteval block |
| `std::meta::queue_injection(ns, seq)` | queues `seq` for injection at namespace scope of `ns` |
| `__builtin_queue_injection(info seq)`, `__builtin_queue_injection_ns(info ns, info seq)` | the consteval front-end builtins behind them |
| entity tokens | `\(r)` with a reflection is the entity when the sequence is parsed |
| note "in token sequence injected here" | on every diagnostic issued while injected tokens are parsed, one per nesting level |
| `members_of(^^C, ctx)` with `C` being defined | returns the members declared so far (P4380R1 §2.4) |
| consteval block in a template that queues | `sorry` at instantiation (M6) |

The two `queue_injection` functions in `<meta>` take `info` and are marked
`// M3 interim`; the merge with M2 replaces them by overloads on
`token_sequence` that call the same builtins.

### Where things happen

- **Queue.** `constexpr_global_ctx::injection_queue` (`constexpr.cc`), one
  per outermost constant evaluation. `cxx_eval_queue_injection` appends a
  `COMPOUND_EXPR` (target namespace or null, `TOKEN_SEQ`) located at the
  call. It refuses, with an error, when the outermost evaluation is not a
  consteval block (`global->consteval_block`, the test `define_aggregate`
  uses), and sets `state_dependent` so that a consteval function calling it
  is not memoised.
- **Hand-over.** At the end of `cxx_eval_outermost_constant_expr`, if the
  evaluation is constant, the queue moves to the static
  `pending_injections`; otherwise it is dropped.
  `cxx_take_pending_injections ()` returns and clears it.
- **Drain.** `cp_parser_consteval_block` (`parser.cc`), right after
  `finish_static_assert` returns, for all three contexts: the parser is past
  the block's `}` and the scope is the enclosing one.
  `cp_parser_drain_injections` handles each entry in order:
  `cp_materialize_injection` makes the copy; then, with the lexer pushed by
  `cp_parser_push_lexer_for_tokens`, a nested run of
  `cp_parser_member_specification_opt` (the block is a member-declaration),
  `cp_parser_statement_seq_opt` (function scope) or
  `cp_parser_declaration_seq_opt` (namespace scope); the next token must
  then be the end of the copy; `cp_parser_pop_lexer`. At block scope the
  block is reached inside the tentative parse of a declaration-statement,
  which is committed first. At namespace scope `function_depth` is raised
  around the nested loop: without that, an injected function definition
  runs a collection under the consteval block and a later collection
  crashes (seen only with `--param ggc-min-expand=0 --param
  ggc-min-heapsize=0`; which tree was unrooted was not looked for).
- **Namespace form.** `cp_inject_into_namespace`: `push_nested_namespace`,
  a new `cp_parser` (`cp_parser_new`) over the copy,
  `cp_parser_declaration_seq_opt`, pop. The new parser has no class being
  defined and no function body open, so a class injected into a namespace
  from the middle of another class is complete, member function bodies
  included, before the outer class goes on. `function_depth` is raised for
  the duration so that no collection runs under the waiting parser.
- **Buffers.** Each injection gets a new `vec<cp_token, va_gc>` ending in a
  `CPP_EOF`, recorded in the GC root `injected_buffers` with its site and
  the index of the injection it was made under, and never freed: member
  function bodies, default arguments and default member initializers keep
  pointers into it until the outermost class is complete.
- **Notes.** `cp_parser_push_lexer_for_tokens` looks the token range up in
  `injected_buffers` and, on a hit, pushes an entry on `injection_frames`;
  `cp_parser_pop_lexer` pops it. Because late parsing of member function
  bodies goes through the same two functions, their diagnostics get the
  note too. `maybe_print_injection_context` (`error.cc`, called from
  `cp_diagnostic_text_starter`) prints one line per level by following the
  `parent` links.
- **Templates.** `tsubst_stmt`, `case STATIC_ASSERT` (`pt.cc`): if a
  consteval block evaluated at instantiation queued something, the queue is
  taken and a `sorry` is issued.

### Entity tokens

M1 stores `\(r)` for a reflection `r` as one `CPP_PREPARSED_EXPR` token
holding the `REFLECT_EXPR`, which the parser reads as an expression of type
`info`. That storage is unchanged. The meaning "the entity itself" is given
when the copy for an injection is made (`cp_materialize_injection`), by
rewriting the token into tokens the parser already understands. No grammar
function was changed.

| The reflection is | It becomes |
|---|---|
| the class being defined, in a class-scope injection | the identifier of the class (its injected-class-name), so that `\(cls)(int) { }` declares a constructor |
| any other type | one `CPP_DECLTYPE` token carrying the type; a `class`/`struct`/`union`/`enum` (not after `using`) or a `typename` not followed by `::` written before it is dropped |
| a function template | `template [: r :]` |
| a template followed by `< ... > ::` | `template [: r :]` |
| a class or alias template followed by `<` | `typename [: r :]` |
| another template followed by `<` | `template [: r :]` |
| anything else: variable, function, member, enumerator, namespace, base class, value, ... | `[: r :]` |

Exceptions: after a `typename` written in the sequence no keyword is added;
`[: \(r) :]` is left as it is, so the P3294R2 way of writing a splice keeps
working; `^^ \(r)` becomes `r`.

Consequences:

- Everything P2996 splices can do works: `obj.\(member)`,
  `ptr->\(member)`, `obj.\(base)`, `\(ns)::name`, `\(fn)(args)`,
  `\(var) + 1`, `&\(cls)::member`.
- Whether `<` after a template token starts a template-argument-list is
  decided by GCC's splice rules, which need `template` or `typename`; the
  keyword is chosen from what the reflection is and, for the
  nested-name-specifier case, by scanning the copied tokens for the
  matching `>`.
- A value token (M1: a number or character token carrying the constant) and
  a string token (an ordinary string literal token) needed nothing.

### Rules the paper does not state, and what was chosen

| Point | Choice |
|---|---|
| When queued sequences are injected | When the evaluation of the consteval block that queued them ends, in the order of the calls; both overloads share the queue |
| The evaluation is not a constant expression (error, uncaught exception) | The queue is dropped; nothing is injected |
| `queue_injection` outside a consteval block | Error `'queue_injection' not evaluated from 'consteval' block`, at the call. Also when called from a nested constant evaluation inside the block, such as the initializer of a `constexpr` variable (same rule as `define_aggregate`) |
| First argument of the two-argument form | Must reflect a namespace; an alias is resolved. Anything else is an error at the call, not an exception |
| The sequence argument | Must be a token sequence; error at the call otherwise. With the M2 types this becomes overload resolution |
| Namespace form called inside a class or function body | Allowed. The class or function is left where it is, the declarations are parsed at namespace scope of the target, and parsing resumes. Lookup in the tokens is from the target namespace |
| Where the "current context" form injects | Class body: member declarations of the class being defined. Namespace scope: declarations. Function body, lambda body included: statements of the innermost enclosing block |
| Is each injection complete | Yes. Each sequence is parsed on its own and must be whole declarations or statements; a construct cannot be left open for the next injection |
| Injected access specifier | Stays in effect after the injection |
| Nested injection | A consteval block inside injected tokens is evaluated when the parser reaches it and its queue is drained right there, before the rest of the outer sequence |
| The same sequence injected twice | Each injection has its own copy |
| Empty sequence | Injects nothing |
| Name lookup | Plain identifiers are looked up where the tokens are parsed (not hygienic); entity tokens are not looked up |
| A token for the class being defined | Is the class name, so it can also name a constructor |
| `members_of` on a class being defined | Returns what is declared so far, members injected by earlier blocks included; friends are not members. Only `members_of` was relaxed (and `is_accessible` for its members) |
| consteval block lexically inside a template | GCC defers it to instantiation; a queue there is `sorry` (M6). A template that is never instantiated queues nothing |

### Adaptation of the draft tests

The 40 drafts in `tests-draft/m3` were written for the M2 library. They are
in `g++.dg/token-injection/inject-*.C` with these mechanical changes, to be
reverted after the merge: `std::meta::token_sequence` → `std::meta::info`;
`a += b` → `a = __builtin_token_concat (a, b)`; `list_builder` → manual
separators; `tokenize(v, "ul")` → a value token of that type and `stringize`
→ `str_lit` (in `inject-exit-literal-testing.C`); `constexpr_print_str
(stringize (x))` → `__report_tokens (x)`. Each such place has an `// M2:`
comment. Other changes: the template part of `queue-ns-from-class.C` moved
to `inject-template-sorry.C`; the errors of `queue_injection` outside a
consteval block are expected at the call; `inject-string-no-concat.C` has
`xfail`s for the M1 behaviour (adjacent string tokens are joined when
parsed). Added: `inject-entity-more.C`, `inject-diag-chain.C`,
`inject-contexts.C`, `inject-template-sorry.C`.

### What later milestones can reuse

- **M4 (raw-token macros).** `cp_materialize_injection (seq, site,
  class_scope_p)` gives a parse-ready private copy with entity tokens
  resolved and the site registered for the note chain. Statement and
  declaration positions are then the body of the `else` branch of
  `cp_parser_drain_injections`: commit a tentative parse if there is one,
  `cp_parser_push_lexer_for_tokens`, the nested loop for the scope,
  `cp_parser_require_end_of_injection`, `cp_parser_pop_lexer`. Expression
  position needs the same with `cp_parser_expression` between a tentative
  firewall and a collapse to `CPP_PREPARSED_EXPR` (recon §4); nothing of
  that exists yet. The note text is fixed ("in token sequence injected
  here"); a macro wants its own wording, so `injected_buffer` needs a kind.
- **M6 (class template instantiation).** The queue and the hand-over are
  independent of the parser: `tsubst_stmt` already receives the queue from
  `cxx_take_pending_injections ()` where the `sorry` is. A parser of its own
  over a materialized copy is what `cp_inject_into_namespace` does; M6
  needs the same with `cp_parser_member_specification_opt`,
  `num_classes_being_defined = 1`, and the late passes of
  `cp_parser_class_specifier` run after `finish_struct_1`
  (`recon/spike-late-parse.md`). `injection_parser_frames` roots such
  parsers.
