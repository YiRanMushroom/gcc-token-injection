# Token injection: implementation notes

Experimental implementation of token sequences on GCC trunk. The target was
P3294R2 when the work started and became P4380R1 "Token Sequence Injection"
during milestone M1. This file records where the papers are unclear, where
this implementation differs from them, and why. Problems that are known and
not fixed are in `KNOWN_ISSUES.md`.

Flag: `-ftoken-injection`. It implies `-freflection` (so it needs
`-std=c++26`) and defines `__cpp_impl_token_injection=202410L`.

## M2: `token_sequence`, `token` and the library

M2 replaces the M1 type model. Where this section and the M1 section below
disagree, this section is current; the M1 text is kept as history and its
"Representation" and "Lexing" parts still hold.

### What exists

| Construct | Status |
|---|---|
| `^^{ ... }` | prvalue of class `std::meta::token_sequence`; needs `#include <meta>` |
| `std::meta::token` | class, one token |
| `\(e)` | dispatch of §2 on the type of `e`, done in `<meta>` |
| `\(e...)`, `\(e...; sep)` | pack interpolation, comma or `sep` between elements |
| `${e}`, `${e...}`, `${e...; sep}`, `$name`, `\$name` | §4.2 spellings |
| `\id(e, ...)`, `\tokens(e)` | P3294R2 spellings, kept as rewrites to `\(std::meta::id(e, ...))` and a checked `\(e)` |
| `token_sequence` members | default / `initializer_list<token>` / explicit range constructors, `begin`, `end`, `size`, `empty`, `[]`, `front`, `back`, `subseq`, `+=`, `+`, `==` |
| free functions | `id`, `str_lit`, `tokenize`, `stringize`, `token_kind_of`, `operator_of(token)`, `identifier_of(token)`, `punctuator_of`, `symbol_of(punctuator)` |
| types | `token_kind`, `punctuator`, `list_builder` |
| printing | `std::constexpr_print_str(stringize(ts))`; `__report_tokens(x)` still works |

Not in M2: injection of any kind, macros, hooks, cloning,
`-ftoken-reflections`, `-fmetaclass`.

### Representation, and why

- `std::meta::token_sequence` and `std::meta::token` are ordinary library
  classes in `<meta>`. Each has exactly one data member, an `info` whose
  value is a reflection of kind `REFLECT_TOKENS` (the M1 value). A `token`
  holds a sequence of exactly one token.
- Why a wrapper class and not a new fundamental type: the front end already
  knew how to evaluate, compare, copy, substitute and print the M1 `info`
  value, and a class gets `+`, `+=`, `[]`, members and conversions from the
  library for free. No new type node, no changes to overload resolution,
  conversions, mangling or `tsubst`.
- The compiler turns the literal into the call
  `std::meta::__tokens_literal(<info>)`, where `<info>` is the M1 constant
  (no interpolator) or the M1 `TOKEN_SEQ_EXPR`. That is the only place the
  parser needs the library, and it is why a literal without `<meta>` is the
  error "a token sequence literal requires '#include <meta>'".
- Each interpolator is parsed where the literal is written into a call
  `std::meta::__interp(e)`, `__interp_comma(e...)`, `__interp_list(sep, e...)`
  or `__interp_tokens(e)`. The call returns a `token_sequence`; evaluating
  the `TOKEN_SEQ_EXPR` splices each result at its placeholder. The dispatch
  of §2 is an `if constexpr` chain inside `__interp`, so it is ordinary
  overload-free library code and pack expansion is an ordinary pack
  expansion in a call.
- Front-end builtins behind the library (all take and return `info`, all
  usable only in constant evaluation): `__builtin_token_id`,
  `__builtin_token_str_lit`, `__builtin_token_concat`,
  `__builtin_token_seq(op, ...)` (0 value token, 1 entity token, 2 subseq,
  3 tokenize, 4 from `operators`, 5 from `punctuator`),
  `__builtin_token_query(op, info)` (0 size, 1 kind, 2 `operators` value or
  0, 3 `punctuator` value or -1), `__builtin_token_stringize(info)`. They are
  implementation details; user code uses the library names.
- In the front end, `token_seq_of_value (tree)` (`cp-tree.h`) gives the
  `TOKEN_SEQ` for a constant that is either the `info` or a
  `token_sequence` / `token` object (a `CONSTRUCTOR` with that one member).
  Anything that receives a sequence from user code should go through it.

### How tokens made by the compiler are stored (for M3)

| Token | Stored as |
|---|---|
| entity, `\(^^int)` | `CPP_PREPARSED_EXPR` whose value is the `REFLECT_EXPR` |
| value, `\(42)`, `\(1.5)`, `\(true)`, `\(E::a)` | `CPP_PREPARSED_EXPR` whose value is the constant (with its type) |
| string value, `\("abc"sv)`, `str_lit(...)` | ordinary `CPP_STRING` token, spelling rebuilt with escapes |
| identifier, `id(...)`, `\$name` | ordinary `CPP_NAME` |
| `\(operators)`, `\(punctuator)` | the ordinary punctuator / keyword tokens |
| interpolator of this literal | `CPP_OTHER` with `u.value == void_node` (placeholder, never survives evaluation) |
| backslash of a nested literal's interpolator | `CPP_OTHER` with null value, followed by the raw tokens |

A `CPP_PREPARSED_EXPR` is what the parser already accepts as a finished
primary-expression, so a value token parses as that constant. An entity
token today parses as an expression of type `info` (that is why
`[:\(type):]` works). P4380R1 wants it to *be* the entity ("a token whose
meaning is the type int"); M3 has to give `CPP_PREPARSED_EXPR` holding a
`REFLECT_EXPR` that meaning where a sequence is parsed (type-specifier,
id-expression, nested-name-specifier, template-name).

Locations: tokens of a literal keep their source locations. Tokens made by
`id`, `str_lit`, `tokenize`, value and entity interpolation get the
location of the user's call (the innermost call on the constexpr call stack
that is not written in the file of the builtin call, `cx_user_call_location`).
Diagnostics of the builtins use the same location.

### Differences from P4380R1 §4.1

1. **`token` is a class**, not "an unspecified scalar type". It is
   trivially copyable and has one `info` member. A scalar would have needed
   a new fundamental type.
2. **Element access returns `token` by value**: `operator[]`, `front()`,
   `back()` and `*iterator`. §4.1 has `token const&`. There is no array of
   `token` objects to refer to; the tokens live in the compiler.
3. **`begin()` / `end()` return `token_sequence::iterator`**, a random
   access iterator class (a sequence and an index), not `token const*`.
   The range is random access and sized, not contiguous.
4. **No `data()`.** For the same reason.
5. **`token == token` exists** (§4.1 only lists sequence comparison; `token`
   converts to `token_sequence`, and the paper's examples compare
   `poem[0] == ^^{ if }`).
6. **`stringize` has an overload for `token`**; `identifier_of(token)` is
   implemented with it.
7. **`std::constexpr_print_str`, `constexpr_warning_str`,
   `constexpr_error_str`** (P2758) are not in this GCC's library; `<meta>`
   declares them in namespace `std` when the flag is on, on top of the
   existing `__builtin_constexpr_diag`. The output is
   `note: constexpr message: <text>` at the user's call.
8. **`token_sequence(range)` is explicit and takes any input range of
   things convertible to `token`.**

Everything else in §4.1 has the paper's signature.

### Decisions on points the paper leaves open

Each was marked `DECISION NEEDED` in the M2 test drafts; the tests in
`gcc/testsuite/g++.dg/token-injection` now say `DECIDED` and assert the
behaviour.

Type and access (§4.1)

- Out-of-range `[]`, `front()`, `back()` on an empty sequence, `*end()`:
  throw `std::meta::exception`, so the evaluation is not constant unless
  caught.
- `subseq(pos, n)`: like `basic_string::substr`. `n` past the end is
  clamped, `pos > size()` throws.
- Wrong-kind queries (`identifier_of` on a keyword, `operator_of` on an
  identifier, `punctuator_of` on a number): throw `std::meta::exception`.

Equality (§4.1 gives `==` without a criterion)

- Same kind and same value, whitespace and location ignored. Identifiers
  and keywords by identity, strings by spelling, numbers by type and value
  (the spelling of a number is lost in GCC's lexer: `^^{ 0x10 } == ^^{ 16 }`,
  `^^{ 1 } != ^^{ 1u }`).
- Alternative tokens and digraphs compare by spelling:
  `^^{ and } != ^^{ && }`, `^^{ <: } != ^^{ [ }`. (Changed from M1.)
- Entity tokens: equal when the reflections are `==`. Value tokens: equal
  when type and value are equal. A value token never equals a literal
  token: `^^{ \(16) } != ^^{ 16 }`, as §2 says ("the value 16, not an
  integer literal"). (Changed from M1, where they were equal.)
- A string value is the exception: `\("abc"sv)` and `str_lit("abc")` are
  both the ordinary literal token `"abc"`, and equal `^^{ "abc" }`. There
  is no "string value that is not a literal".

Token kinds (§4.1 lists the enumerators only)

- `true`, `false`, `nullptr`, `this`: `keyword`.
- `or`, `and`, `bitor`, `not_eq`, ...: `keyword`, following the paper's
  count of "15 keywords" in the poem. `operator_of` and `punctuator_of`
  still accept them and give the same enumerator as the symbol.
- Value and entity tokens: `annotation`. The paper does not say what
  `annotation` is for.
- `unknown`: whatever is left. In practice only the backslash of an
  interpolator that belongs to a nested literal; GCC's lexer rejects `@`
  and a stray backquote before a literal could capture them.
- `literal`: numbers, characters, strings, user-defined literals.

Punctuators and operators

- `enum class punctuator` has one enumerator for every punctuator and
  operator token, in the style of the paper's eight names (`left_brace`,
  `colon_colon`, ... `hash_hash`). `punctuator_of` accepts every token of
  kind `punctuator` and the alternative tokens; a digraph gives the same
  enumerator as the primary spelling and `symbol_of` gives the primary
  spelling.
- `operator_of(token)`: every single-token operator, plus `new`, `delete`,
  `co_await`. `(`, `)`, `[`, `]` are punctuators only.
- `\(operators)`: the token(s) of the symbol. `op_parentheses` and
  `op_square_brackets` give two tokens, `op_array_new` gives `new [ ]`, so
  that `operator \(op)` always declares the operator, although §2 says
  "that token".

Interpolation (§2)

- "Convertible to" means implicitly convertible (`is_convertible_v`). A
  type with an explicit conversion to `token_sequence`, and a
  `vector<token>`, fall through to the value case and are an error there.
- Order of the dispatch: convertible to `token_sequence` (this includes
  `token`), convertible to `info`, `operators`, `punctuator`, value.
- Values that can become a token: arithmetic and enumeration types, and
  strings (string literal, or a class with `size()` and `data()`, `char`
  or `char8_t` only). Pointers, `nullptr` and other classes are an error
  ("a value of type 'T' cannot become a token").
- `\(e...)`: the separator is a comma. `\(e...; sep)`: `sep` is an
  assignment-expression interpolated like `\(sep)`, evaluated once per
  evaluation of the literal. The separator is emitted between all elements,
  empty ones included (`list_builder` is the tool that skips empty pieces).
  The pattern before `...` is an assignment-expression.
- Nested literals: an interpolator inside an inner `^^{ }` belongs to the
  innermost literal. The outer literal copies it as raw tokens (the
  backslash is a token of kind `unknown`; `$x` stays the identifier `$x`).
  It is parsed and evaluated when the inner literal itself is parsed, which
  needs injection (M3). Consequences: inside an inner literal `\(x)`, `$x`
  and `${x}` are three different token sequences, and `\$n` is two tokens.
  (Changed from M1, where the outermost literal owned every interpolator.)

`$` (§4.2)

- GCC lexes `$` as an identifier character, so `$name` arrives as one
  identifier token `$name`. Inside a literal it is the interpolation of the
  expression `name`; `$a$b` is two interpolations (the token is split at
  each `$`), `$$x` is an error.
- `$name` is exactly one identifier. `$ns::value` interpolates `ns` alone
  (an error if `ns` is not an expression); write `${ns::value}`. `$this`,
  `$1` are errors.
- `${e}` is `\(e)`, including `${e...}` and `${e...; sep}`. `$e...` is not
  a pack interpolation.
- A lone `$` (followed by whitespace or by anything but `{`) is an error;
  the identifier `$` is written `\$`. `\$name` is the identifier `$name`.
- Outside a literal nothing changes: `$x` is an ordinary identifier, and a
  macro argument is not "inside a token sequence".
- A preprocessor macro named `$M` is expanded before the literal exists.

Library functions

- `id(pieces...)`: strings, characters and integers concatenated; the first
  piece must be a string; the result must be an identifier and not a
  keyword (`id("int")` is an error, so `token_kind_of(id(...))` is always
  `identifier`). `$` is allowed in the name.
- `str_lit()` is `""`, `tokenize()` is the empty sequence.
- `tokenize(pieces...)` concatenates first and lexes once (`tokenize(v, "ull")`
  is one token). The text goes through GCC's preprocessor as if it were
  source text after the end of the main file: **macros are expanded**
  (§2 says token sequences are after preprocessing; nothing is said about
  `tokenize`). Unbalanced braces are accepted.
- `stringize` returns `const char*` to a string literal. Spacing: a space
  where the source had whitespace, and wherever leaving it out would make
  the text lex differently; tokens made by the compiler have no whitespace
  of their own and the first token of an interpolation is spaced like the
  interpolator was. So `stringize(^^{ popcount(1ull) })` is
  `popcount(1ull)`. An entity token prints as `^^int`, a value token as its
  value. `tokenize(stringize(s)) == s` holds when `s` has only source tokens.
- A `const char*` piece must point to the start of a string literal.

Other

- `^^` and `{` may be separated by whitespace.
- The literal is a primary-expression, so `^^{ a }[0]` and
  `^^{ a }.size()` parse.
- `__report_tokens` is kept (it takes a `token_sequence`, a `token` or the
  raw `info`); the paper's spelling `std::constexpr_print_str(stringize(ts))`
  works too.

## M1: token sequences as values

*Superseded in part by M2 (above): the type model, `+`/`+=`, `$e`, the
return types of `id`/`str_lit`, what a value token is, the equality of
alternative tokens, the owner of a nested interpolator and where `id`
errors are reported. "Lexing" and "Representation" are current, except that
operand 1 of `TOKEN_SEQ_EXPR` now holds calls to `std::meta::__interp*`
with no kind in `TREE_PURPOSE`.*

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

Written on branch `m3-queue-injection` on top of M1 (`b468bddbc67`), in
parallel with M2, then merged into `token-injection` after M2 and moved to
the M2 type model. This section describes the merged state; "After the
merge with M2" below lists what the merge changed and decided.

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

The two `queue_injection` functions in `<meta>` have the paper's signatures,
`queue_injection(token_sequence)` and `queue_injection(info ns,
token_sequence)`; a single `token` has to be wrapped
(`token_sequence{t}`), as in the paper. The builtins still take `info` (the
wrappers pass the member) and read it with `token_seq_of_value`, so they
also accept a `token_sequence` object if one ever reaches them.

### After the merge with M2

- **Types.** A reflection, a string or a `list_builder` passed to
  `queue_injection` is now an overload resolution error ("no matching
  function"), not the builtin's "argument of 'queue_injection' is not a
  token sequence" (that text is still there for direct calls of the
  builtin). `list_builder` converts implicitly, so
  `queue_injection(lb)` works.
- **Value tokens** are `CPP_PREPARSED_EXPR` holding the typed constant (M2)
  and are copied into the injection as they are; the parser reads one as a
  finished primary-expression of that type and value. Nothing was needed.
  A value token is therefore not a literal *token*: it cannot be the
  operand of a user-defined-literal suffix or of string concatenation, and
  `-\(1)` is unary minus applied to the constant.
- **Placeholders** (`CPP_OTHER` with `void_node`) exist only inside the
  operand of a `TOKEN_SEQ_EXPR`; `cp_materialize_injection` asserts that
  none is in a sequence it copies.
- **Nested literals.** A literal inside injected tokens is parsed by the
  ordinary `cp_parser_token_sequence` reading from the injected buffer; the
  raw backslash (`CPP_OTHER` without a value) and the `$name` identifiers
  that the outer literal copied are its interpolators there, looked up in
  the scope where the injected tokens are being parsed. No code was needed;
  `inject-nested-literal.C` covers `\(e)`, `$name`, `${e}`, `$a$b`,
  `\$name`, `\id`, `\tokens`, packs with a separator, three levels, a late
  parsed member function body and a literal first met in a tentative parse.
  The in-place rewriting that `$name` does (KNOWN_ISSUES 19) happens on the
  injection's private copy, never on the tokens of the `TOKEN_SEQ`.
- **Adjacent string literals: DECIDED, differs from the paper.** Adjacent
  string tokens in an injected sequence are concatenated when the tokens
  are parsed, wherever they came from (one literal, interpolation, `+`,
  `str_lit`, a string value). The paper concatenates in phase 6, before
  capture, and never afterwards, so `^^{ \(abc) \(def) }` with two string
  sequences is ill-formed there when injected. Here a literal captures
  `"abc" "def"` as two tokens (M2 decision; GCC concatenates in the parser,
  not the lexer), and that sequence has to inject as one string; at parse
  time the two cases are the same tokens. Every program the paper accepts
  means the same; the paper's error case is accepted. Making it an error
  would need concatenation at capture (changing `size()` and `==` of M2)
  plus a mark on string tokens that have been through it.
  Test: `inject-string-no-concat.C`.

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

M1 and M2 store `\(r)` for a reflection `r` as one `CPP_PREPARSED_EXPR`
token holding the `REFLECT_EXPR`, which the parser reads as an expression of
type `info`. That storage is unchanged. The meaning "the entity itself" is given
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
- A value token (`CPP_PREPARSED_EXPR` holding the constant; a
  `REFLECT_EXPR` is what tells an entity token from it) and a string token
  (an ordinary string literal token) needed nothing.

### Rules the paper does not state, and what was chosen

| Point | Choice |
|---|---|
| When queued sequences are injected | When the evaluation of the consteval block that queued them ends, in the order of the calls; both overloads share the queue |
| The evaluation is not a constant expression (error, uncaught exception) | The queue is dropped; nothing is injected |
| `queue_injection` outside a consteval block | Error `'queue_injection' not evaluated from 'consteval' block`, at the call. Also when called from a nested constant evaluation inside the block, such as the initializer of a `constexpr` variable (same rule as `define_aggregate`) |
| First argument of the two-argument form | Must reflect a namespace; an alias is resolved. Anything else is an error at the call, not an exception |
| The sequence argument | Must be a `token_sequence` or convert to one implicitly (`list_builder` does, `token`, `info` and strings do not): overload resolution |
| Adjacent string literal tokens in an injected sequence | Concatenated when parsed, wherever they came from (differs from the paper, see "After the merge with M2") |
| An interpolator in a literal that is inside injected tokens | Parsed and evaluated when the injected tokens are parsed, in that scope |
| `\(x)` / `$x` in a consteval block or lambda, `x` a `constexpr` local of the enclosing function | Not an odr-use, no capture needed: the operand is replaced by the variable's value |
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

The 40 drafts in `tests-draft/m3` were written for the M2 library. On the M3
branch they were adapted to the M1 representation (`// M2:` comments); after
the merge 35 of them are the drafts again, byte for byte except
`inject-conditional.C` (parentheses around `^^Yes::type != ^^int`, which
GCC needs before `&&`). The other five differ from their drafts on purpose:
the template part of `queue-ns-from-class.C` is in `inject-template-sorry.C`
(M6); in `inject-queue-ns-outside-block.C` and
`inject-queue-outside-consteval-block.C` the error is expected at the
`queue_injection` call; `inject-queue-order.C` does not keep a
`constexpr std::vector`; `inject-string-no-concat.C` asserts the decision
above. Two things the M3 branch had to work around now pass as drafted: the
error for an identifier made by `std::meta::id` is at the `id` call
(`inject-diag-location.C`), and a local `constexpr` sequence is interpolated
inside a consteval block (`inject-exit-literal-testing.C`).
Added on the M3 branch: `inject-entity-more.C`, `inject-diag-chain.C`,
`inject-contexts.C`, `inject-template-sorry.C`. Added by the merge:
`inject-nested-literal.C`, `inject-token-kinds.C`.

### What later milestones can reuse

- **M4 (raw-token macros, `immediate_injection`).** A macro's result and
  the argument of `immediate_injection` arrive as constants: get the
  `TOKEN_SEQ` with `token_seq_of_value`. Build the `args` / `receiver`
  sequences from lexer tokens with `build_token_seq_reflection` and wrap
  them like the literal does (`build_std_meta_call (loc,
  "__tokens_literal", ...)`). Always parse a materialized copy, never the
  `TOKEN_SEQ` itself: `$name` in a nested literal rewrites tokens in place.
  `cp_materialize_injection (seq, site,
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


## M4: raw-token macros `name!(...)` and `immediate_injection`

Flag: `-fproc-macro` (implies `-ftoken-injection`). The design deviates
from P4380R1 on purpose (no `__macro`, no typed parameters, no compiler
side comma splitting); the authoritative text is the project's
`recon/milestones-r1.md`, rows M4 and M5.

### What exists

- `name!(...)`, `name![...]`, `name!{...}`, with `name` optionally
  qualified (`::m!()`, `ns::m!()`, `Class::m!()`), in statement position,
  declaration position (namespace scope and class member) and expression
  position.
- A macro is an ordinary `consteval` function. `name!(toks)` is the call
  `name(receiver, args)` with two `std::meta::token_sequence` arguments:
  `receiver` is empty (M7 fills it), `args` is every token between the
  brackets, unsplit and unparsed. The returned tokens are parsed where
  the call stands; macro calls in them are expanded in turn (rescan is
  nothing special: the expansion is parsed by the same parser functions).
- `std::meta::immediate_injection(token_sequence)`: parses the tokens at
  once, in the scope of the `consteval` block being evaluated, before it
  returns. Works at namespace, class and block scope under
  `-ftoken-injection` (no `-fproc-macro` needed).
- Diagnostics inside an expansion carry the line
  "in expansion of macro 'name'" (location of the call), chained through
  nested expansions and mixed with "in token sequence injected here".

### Where things happen (all in `cp/parser.cc` unless said)

- `cp_parser_macro_call_p`: is the token run at the lexer head
  `[::] id (:: id)* ! ( | [ | {`? Returns the 1-based index of `!`. Also
  accepts an already collapsed `CPP_NESTED_NAME_SPECIFIER` followed by
  `id !`. Only tried when `flag_proc_macro`.
- `cp_parser_macro_args`: collects the tokens up to the matching closing
  bracket.
- `cp_parser_macro_call (parser, receiver, &site, &name)`: looks the name
  up, builds the two `__tokens_literal` arguments, `finish_call_expr`,
  `cxx_constant_value`, returns the `TOKEN_SEQ`. `receiver` is a
  `vec<cp_token, va_gc> *` and NULL today: this is the M7 entry point.
- `cp_parser_macro_call_in_place (parser, kind)`: kind 0 statement, 1
  namespace-scope declaration, 2 member-declaration. Pushes a lexer with
  `cp_materialize_injection (seq, site, class_scope_p, macro_name, extra)`
  and loops over `cp_parser_statement` / `cp_parser_declaration` /
  `cp_parser_member_declaration` until the pushed lexer is empty. Hooks:
  top of `cp_parser_statement`, `cp_parser_declaration`,
  `cp_parser_member_declaration`.
- `cp_parser_macro_call_expression`: hook in `cp_parser_postfix_expression`
  (reached from the `default:` case through `keyword = RID_AT_END`). The
  expansion is parsed with `cp_parser_expression` on a pushed lexer and
  the result returned as a primary-expression.
- `immediate_injection` is `__builtin_immediate_injection`
  (`CP_BUILT_IN_IMMEDIATE_INJECTION`), evaluated in
  `cxx_eval_immediate_injection` (`constexpr.cc`), which calls
  `cp_immediate_injection (fn, seq, site)` in the parser.
  `cp_parser_consteval_block` records `{parser, closure type, member_p}`
  in `cur_consteval_block` around `finish_static_assert`; the evaluator
  checks that the function being evaluated at the bottom of the call stack
  is that closure's call operator. During instantiation there is no such
  frame: `sorry`.
- The note line: `injected_buffer` has a `macro` field; the printer in
  `cp/error.cc` (`maybe_print_injection_context`) prints the macro form
  when it is set.

### Decisions

1. **What is a macro (user, 2026-12-01).** Anything that ordinary overload
   resolution accepts for two `token_sequence` arguments and that turns
   out to be a `consteval` function. So: overload sets, templates,
   `const token_sequence &` parameters, variadics, and extra parameters
   with default arguments all work. Default arguments are evaluated at the
   expansion like the body is, so
   `std::meta::info where = std::meta::macro_expansion_context()` as a
   third parameter is the same as calling it in the body
   (`macro-signature.C`). A name that is not a function (variable, type,
   namespace, lambda object, enumerator) is "is not a macro"; a
   non-`consteval` function is "is not a macro: it is not 'consteval'".
2. **The result** is converted to `std::meta::token_sequence` as by
   `return` (so a macro may return `list_builder`).
3. **No ADL**: both arguments are `std::meta` types, ADL would only ever
   add `std::meta`. Lookup is the ordinary unqualified or qualified lookup
   of the name; a block-scope declaration hides as usual.
4. **Brackets in the argument.** `()`, `[]`, `{}` must all balance, of any
   kind, not only the kind that opened the argument ("mismatched ')' in
   macro argument"). `<>` never count. The preprocessor has run: `#define
   COMMA ,` gives a real comma, and a `)` from a preprocessor macro is a
   real `)`.
5. **`name !(x)` and `name != x`.** `name !(x)`, with any whitespace, is a
   macro call when `-fproc-macro` is on (tokens, not spelling). `name != x`
   is one `!=` token and never a call; `name!=(0)` compares.
6. **Expression position: one expression, as if parenthesised.** The
   expansion is parsed with `cp_parser_expression` to its end and is a
   primary-expression: `id!(1 + 2) * 3` is 9. The drafts assumed C-macro
   behaviour (7); changed in the tests. Consequences: a top-level comma in
   the expansion is the comma operator, not an argument separator;
   `decltype(id!(x))` is `int&` (the parenthesised meaning); an expansion
   that is not one complete expression is an error; an empty expansion is
   "the expansion of macro 'm' is empty where an expression is expected".
7. **Statement position vs expression statement.** A macro call at the
   start of a statement is a statement macro (expansion parsed as
   statements) unless the token after its closing bracket continues an
   expression (`. -> .* ->* ( [ = op= ? , << >> / % ^ | || < > <= >= ==
   != <=>`); then the statement is an ordinary expression-statement that
   starts with an expression-position call. `+ - * &` after the bracket do
   not count (they start the next statement just as well); write
   `(m!(a)) + 1;` for those.
8. **The `;` after a call** in statement or declaration position belongs
   to the expansion: appended when the expansion does not end in `;`,
   dropped when it does. So `m!(x);` is one statement under `if`/`else`
   either way, and `assert_eq!(a, b);` works with a `do { } while (false)`
   expansion. No `;` after the call is fine when the expansion is complete.
9. **Declaration position** expansions are zero or more complete
   declarations (member-declarations in a class); what they declare is
   visible afterwards (not hygienic; the same for statements: the
   expansion's locals live in the enclosing block).
10. **Templates**: expansion happens when the template is parsed; the
    macro sees tokens, never dependent expressions. `fwd!(u)` in a member
    template works.
11. **Calls that take a token sequence are not memoized** by the constexpr
    call cache (`cxx_eval_call_expression`, `token_args`). Two sequences
    with equal tokens compare equal, so `__tokens_literal` and every
    macro were returning the tokens of the first call with those tokens:
    wrong locations in diagnostics, wrong `source_text_of`.
12. **`immediate_injection`** takes effect before it returns; later code
    of the same block can ask reflection about what was declared
    (`immediate-declare-then-use.C`). It runs before every queued
    injection of the same block (those still run at the block's end).
    Called outside a `consteval` block evaluation (e.g. from a `constexpr`
    variable initializer): "'immediate_injection' not evaluated from
    'consteval' block". At class scope the tokens are member-declarations;
    `nonstatic_data_members_of` / `static_data_members_of` now accept a
    class being defined so that the block can look at them.
13. **A splice in the block's own code cannot use an entity the block
    injects**: the splice operand is evaluated when the block is parsed.

### Adaptation of the draft tests

44 files from `tests-draft/m4` and `m5`. Changed: expectations that
followed in-place expansion (decision 6), `;` handling (8), the drafts'
own `split_commas` helper renamed `my_split_commas` (ADL ambiguity with
the library one), draft bugs (wrong parameter counts, `-` in a
`constexpr_error_str` tag, a non-`constexpr` injected getter). Negative
tests: the `dg-error ""` placeholders were replaced by the diagnostics the
compiler gives, listed with absolute line numbers at the end of each file
(reviewed by reading, not designed).

## M5: `split_commas`, `source_text_of`, `macro_expansion_context`

All three are compiler builtins behind `<meta>` functions.

- `std::meta::split_commas(token_sequence, split_options = {})` returns
  `std::vector<token_sequence>`. Splits at commas outside `()`, `[]`,
  `{}`. Empty input: no pieces (the paper's hand-written version gives
  one empty piece). Other empty pieces are kept (`a,,b` is three, `a,` is
  two). Unbalanced closing brackets are ordinary tokens.
  `struct split_options { bool angle_brackets = false; }` (user,
  2026-12-01): with `.angle_brackets = true`, every `<` opens, every `>`
  closes, `>>` closes two, a `>` with nothing open is ordinary, a closing
  `)`/`]`/`}` also ends the `<` opened inside it, and an unclosed `<`
  keeps the rest in one piece: `a < b, c` is ONE piece. That is the
  documented price; the default is unchanged. Implementation:
  `__builtin_token_seq (6, seq, pos, angle)` returns the piece that starts
  at token `pos`; the library loops.
- `std::meta::source_text_of(token_sequence)` returns `string_view`: the
  text as written from the first character of the first token to the last
  character of the last, whitespace, newlines and comments in between
  included, outer whitespace not. The compiler re-lexes that text and
  compares it with the tokens; if they differ (a preprocessor macro was
  involved, the sequence was concatenated, pieces were removed) the result
  is `stringize(ts)`. A piece from `split_commas` or `subseq` has its own
  text.
- `std::meta::macro_expansion_context()` returns the `info` of the scope
  where the macro call being expanded stands (function, class, namespace;
  the lambdas of `consteval` blocks are transparent). Innermost expansion
  when nested. Outside an expansion: error. It is a stack
  (`macro_contexts`) pushed around the call's constant evaluation, so it
  also works in default arguments (M4 decision 1).
- Added beyond the brief: `std::meta::source_location_of(token_sequence)`
  (location of the first token; default `source_location` when empty),
  and a `std::source_location` value can be interpolated with `\( )` (it
  becomes a value token; needed for the assertion macro to print the line
  of the call).

### What M7 and M8 can reuse

- M7 `expr.name!(...)`: `cp_parser_macro_call` already takes the receiver
  tokens; pass the tokens left of the `.`/`->` and reuse
  `cp_parser_macro_args`. The hook belongs in the postfix loop of
  `cp_parser_postfix_expression`; the receiver's tokens must be saved
  before they are parsed (or re-collected from the lexer buffer between
  two saved positions).
- M8 expression macros: `cp_parser_macro_call_expression` is the whole
  "evaluate, push lexer with macro name, parse one expression, pop"
  pattern; only the way the callee is chosen differs. `macro_contexts`,
  the note chain and `cp_materialize_injection (..., macro, extra)` are
  independent of how the macro was found.
- `cur_consteval_block` tells any builtin whether it runs inside a
  `consteval` block that is being parsed, and with which parser.

## M7: receiver form `expr.name!(...)` and `expr->name!(...)`

Flag `-fproc-macro`. Project design (`recon/milestones-r1.md`, row M7), not
the paper's member macros.

### What exists

- `postfix-expression . name ! ( ... )` and `-> name ! ( ... )`, with `[]`
  and `{}` brackets as well, is the call `name(receiver, args)` of a
  raw-token macro (M4): `receiver` is the tokens of the postfix-expression
  left of the operator as written, `args` the bracket contents. The
  expansion replaces the whole `expr.name!(...)` and is itself the
  postfix-expression so far: `x.m!(1).size()` and `a.self!().value!()` work.
- `name` is a single identifier found by ordinary unqualified lookup at
  the call. No member lookup, no ADL, the receiver's type plays no part,
  so nothing is dependent and the call expands when a template is parsed.
- `std::meta::macro_receiver_is_arrow()` (`__builtin_macro_receiver_is_arrow`,
  `CP_BUILT_IN_MACRO_RECEIVER_ARROW`): true while a call written with `->`
  is being evaluated; false for `.` and for `name!(...)`; innermost call
  when nested; an error outside an expansion. Works in a default argument
  of the macro. **Main session default** for the question the milestone
  leaves open ("can a macro tell `.` from `->`"); not confirmed by the
  user.
- Statement position and namespace-scope declaration position:
  `log.debug!("x");` expands to statements, `a.b.declare!(n);` at namespace
  scope to declarations.

### Where things happen (`cp/parser.cc`)

- **Pristine tokens.** Parsing rewrites tokens in place (`CPP_TEMPLATE_ID`,
  `CPP_NESTED_NAME_SPECIFIER`, `CPP_DECLTYPE`, `CPP_PREPARSED_EXPR`, purged
  tokens), so the receiver cannot be read back from the lexer buffer after
  it was parsed. With `-fproc-macro` a copy of every token buffer is kept
  from before parsing: `main_pristine_tokens` (the whole main buffer,
  copied at the end of `cp_lexer_new_main`; `main_token_base` is the
  buffer's address) and `injected_buffer::pristine` (each buffer made by
  `cp_materialize_injection`). `cp_pristine_tokens (first, last)` maps two
  token pointers of one live buffer to the copy. Every lexer reads from
  one of those buffers (late-parsed member function bodies and default
  arguments are caches pointing into them), except the buffers of OpenMP
  constructs. Cost: the main buffer twice, only under `-fproc-macro`.
- **Expression position.** `cp_parser_postfix_expression` remembers its
  first token (`recv_start`); in the postfix loop, `.`/`->` followed by
  `name ! bracket` calls `cp_parser_macro_call_expression (parser,
  recv_start)`, which takes the pristine tokens `[recv_start, dot)`,
  consumes the operator and goes on as in M4. The tree built for the
  receiver is dropped. Under a tentative parse the firewall replaces the
  tokens from `recv_start` (not from the name) by the parsed expansion.
- **Statement / declaration position.**
  `cp_parser_receiver_macro_in_place (parser, kind)`, called at the M4
  hooks in `cp_parser_statement` (kind 0) and `cp_parser_declaration` (1).
  A token scan finds the first `.`/`->` outside brackets that is followed
  by `name ! bracket` and whose closing bracket is not followed by a token
  that continues an expression (M4 decision 7, same token list). Then a
  postfix-expression is parsed tentatively from the start of the
  statement; the postfix loop stops when it stands at that very token
  (`receiver_stmt_dot`, `receiver_stmt_hit`). If it did, the statement is
  the macro call with the tokens before it as receiver
  (`cp_parser_macro_call_in_place`), otherwise the tentative parse is
  abandoned and the statement is parsed as usual (where the call, if
  reached, is in expression position).
- `macro_contexts` entries are now `{scope, arrow}`.

### Decisions

1. **The receiver is what the postfix-expression parser consumed** before
   the operator: `a + b.f!()` gives `b`, `-a.f!()` gives `a`, `(a).f!()`
   gives `(a)`, `S{}.f!()` gives `S{}`, `W<int>{3}.f!()` gives the six
   tokens as written (not a template-id token).
2. **A macro call inside the receiver** (`a.self!().n!()`) is expanded by
   the compiler's own parse of the receiver, but the outer macro gets the
   tokens as written (`a . self ! ( )`), which are expanded again when its
   expansion is parsed.
3. **The receiver is parsed once by the compiler and discarded.** Errors in
   it are reported even if the macro never uses it; a lambda or a template
   instantiation in it happens once there and once per paste. Nothing is
   evaluated by that parse.
4. **`.` vs `->` is spelling only.** `s->f!()` with a non-pointer `s` and
   `p.f!()` with a pointer are accepted; the operator is never applied.
   `.*` and `->*` are not receiver forms.
5. **Only `. identifier !`.** `x.ns::m!()`, `x.template m!()`, `x.~S!()`
   are ordinary member access followed by `!` (errors of that parse).
   `3.twice!()` is a pp-number problem as in ordinary C++; `(3).twice!()`.
6. **No implicit `*this`.** `debug!(x)` in a member function has an empty
   receiver. A `static consteval` member with the macro signature is found
   where unqualified lookup finds it (inside the class) and nowhere else.
7. **Statement position follows M4**: the `;` belongs to the expansion;
   `x.m!() + 1;` is a statement macro followed by `+ 1;`. When several
   calls stand outside brackets in one statement, the statement macro is
   the first one whose closing bracket is not followed by a continuing
   token (`a.get!().v.add!(1);` : `add`, receiver `a.get!().v`).
8. **Class scope**: no receiver form in member-declaration position.

### Adaptation of the draft tests

`tests-draft/m7` (8 files) became `receiver-*.C` (10 files). Changed:
the exit example's per-level macros call one shared `log_macro(level,
receiver, args)` instead of nesting a literal (an interpolation belongs to
the innermost literal here, so the draft's `\(e)` inside the inner literal
could not see the loop variable); `arrow-form.C` asserts the builtin
instead of "cannot tell"; the error lines of `receiver-evaluation.C` moved
to `receiver-evaluation-neg.C`; new `receiver-statement.C`. Negative tests
are blessed as in M4.

### What M8, M6 and X2 can reuse

- `cp_pristine_tokens (first, last)` gives the tokens as written for any
  range the parser has already consumed, in the main buffer or in injected
  tokens. M8's operator form uses it for operands; X2 can use it to keep
  the written class body; M6 can take a template body's tokens the same
  way without a second lexing.

## M8: expression macros (`macro_expr`), call form, operator form, template-ids

An expression macro is an ordinary function DECLARATION (no body, return
type `decltype(auto)`) annotated `[[=std::meta::macro_expr(^^impl)]]`.
`f!(a, b)` and `obj.f!(a, b)` parse the arguments as expressions, run
ordinary lookup and overload resolution only to pick a declaration (no
argument is converted, no call is built), then evaluate
`impl(receiver, args)` exactly like an M4/M7 macro, with the tokens as
written, and parse the result as ONE expression in place of the call.
Tests: `macro-expr-*.C` (`macro-expr-position.C` is an older M4 test).

### Where the code is

- `<meta>`: `struct macro_expr { info _M_impl; consteval macro_expr(info); }`.
- `tree.cc`: `macro_expr_annotation (fn)` (the annotation's operand, also
  on a template pattern), `macro_expr_impl (fn)` (the reflected function);
  the return-type check sits in `handle_annotation_attribute`.
- `decl.cc`: "cannot have a body" (`start_preparsed_function`), "is an
  expression macro: write 'f!(...)'" for every other use
  (`require_deduced_type`: such a function is never deduced, so every
  odr-use, call or address-of lands there).
- `call.cc`: `select_function_for_call` (free functions),
  `select_method_for_call` (members; `build_new_method_call` with a flag
  that skips `build_over_call`), `macro_expr_op_slot` (operator form).
- `parser.cc`: `cp_macro_name_kind`, `cp_macro_expr_select`,
  `cp_macro_evaluate` (split out of `cp_parser_macro_call`),
  `cp_parser_operator_macro`, `cp_macro_name_bang` (finds the `!` after a
  name or a template-id), late parse: `cp_macro_expr_instantiate`,
  `cp_operator_macro_instantiate`, `cp_late_parse_expression`,
  `late_bind_template_parms`.
- `cp-tree.def`: `MACRO_EXPR_CALL` (table index, object, arguments);
  `pt.cc` `tsubst_expr` handles it and arms the operator slot.

### Decisions (all open; the user has not confirmed any)

1. **Which kind of macro is `name!(...)`: decided by name lookup alone.**
   - `name!(...)`: lookup finds functions and at least one is annotated:
     expression macro. Finds anything else: raw-token macro (M4). Finds
     nothing (unqualified name): expression macro, ADL may find it.
   - `obj.name!(...)`: SUPERSEDED on 2026-12-01 by "member first", see
     the follow-up section at the end. (Was: unqualified lookup of `name`
     finds functions none of which is annotated: raw-token macro with a
     receiver (M7). Otherwise expression macro.)
   - `name<args>!(...)`, `obj.name<args>!(...)`,
     `obj.template name<args>!(...)`: always expression macro.
   The drafts' rule "expression macro if the arguments parse as
   expressions" was not taken: it needs a tentative parse and makes a typo
   in an argument silently change the meaning. Consequence: there is NO
   fallback. If an annotated declaration is visible, arguments that are
   not expressions, or no viable declaration, are errors even when a
   raw-token function of the same name exists. A raw-token macro in an
   inner scope hides an annotated declaration (ordinary hiding).
2. **`obj.f!(...)` can resolve to a non-member annotated function that
   takes the object as its first parameter.** (The order below was
   replaced on 2026-12-01: members now come before the raw-token macro,
   see the follow-up section.) Order: (a) a raw-token macro
   `f` found by unqualified lookup wins (rule 1); (b) member functions `f`
   of the object's class, selected as `obj.f(args)`; (c) only if the class
   has no member functions named `f`: the free functions `f` from
   unqualified lookup plus ADL, selected as `f(obj, args...)`. Members
   hide free functions completely: if a member `f` exists and is not
   viable, the free ones are not tried (like C++ member access, unlike
   uniform call syntax proposals). For `p->f!(...)` the first argument is
   `*p` (built with `operator->` if overloaded) while the receiver tokens
   stay `p`; the impl asks `macro_receiver_is_arrow()`.
3. **The selected function decides, not the name**: if overload
   resolution picks an unannotated function, the call is an error
   ("selects X, which is not an expression macro"). Mixed overload sets
   are allowed.
4. **The impl is not checked at the declaration**; a wrong impl
   (not a function, wrong signature) is diagnosed at the first call.
5. **Arguments are parsed once to select and their tokens are parsed
   again inside the expansion.** Outside templates the selection parse is
   an unevaluated operand. Inside templates it is evaluated, so that a
   lambda captures what a type-dependent call's arguments name. Side
   effects of the first parse on the compiler (lambda closure types,
   instantiations) remain. *Superseded 2026-12-01 (round b, parse
   cache): the selection parse is always evaluated and its result is
   used where the expansion has the argument's tokens whole.*
6. **Annotation of the selected specialization.** For a function
   template, the annotation is read from the specialization overload
   resolution selected, i.e. with deduced and explicit template arguments
   substituted: `[[=macro_expr(^^cast_impl<T>)]]` evaluates
   `cast_impl<long>` for `cast_to<long>!(x)`. Nothing was needed for
   this beyond reading `DECL_ATTRIBUTES` of the specialization: the
   reflection branch already substitutes annotations.
7. **Template-ids.** `cp_macro_name_bang` recognises
   `name < ... > ! bracket` by counting brackets (`<`/`>` only outside
   `()[]{}`; `>>` closes two). The template arguments are parsed with
   `cp_parser_enclosed_template_argument_list`; if an earlier tentative
   parse already made a `CPP_TEMPLATE_ID` token, its arguments are used.
   Raw-token macros keep the simple-identifier rule.
8. **`[: r :]` as a template argument for a template template
   parameter** (P2996 splice-template-argument) was missing in the base
   for function templates (`std::ranges::to<[:^^std::list:]>(v)` failed);
   added at the top of `cp_parser_template_argument` for non-dependent
   splices of class templates, alias templates and template template
   parameters. This is what `\(^^C)` in `std::ranges::to<\(^^C)>(...)`
   becomes.
9. **Type-dependent calls** (object, an argument, an explicit template
   argument or the name is dependent): a `MACRO_EXPR_CALL` node keeps the
   object and the arguments (for substitution and selection) and an index
   into `late_macro_table` (name, lookup result, receiver and argument
   tokens, `current_template_parms`, explicit template arguments). At
   instantiation the arguments are substituted (unevaluated), the
   declaration is selected, the impl evaluated and the expansion parsed by
   a fresh parser (spike branch `spike-late-parse`): the template
   parameter names of the enclosing templates are bound to the
   instantiation's arguments in a block scope
   (`late_bind_template_parms`), local variables are found because the
   instantiated function body is the current scope, and capture proxies
   are accepted by lookup while `late_parse_depth` is set. A non-dependent
   call inside a template is expanded when the template is parsed.
10. **Operator form.** The annotation on an `operator` declaration; the
    call site writes the operator, no `!`. When `build_new_op` or
    `build_op_subscript` selects an annotated function while the parser
    (or `tsubst_expr`) has armed `macro_expr_op_slot`, the function is
    handed back instead of a call and the operator expression is replaced
    by the expansion of `impl(receiver, args)`. *Changed 2026-12-01
    (round b): the left or only operand is the receiver, the right
    operand is args; the rest of this item describes the first version:*
    **receiver EMPTY and args = the operands' tokens joined by commas**
    (main session's default, open): `a @ b`, `a @= b`, `a = b`: `a , b`;
    `@a`, `a++`, `a--`: `a`; `a[i]`: `a , i`; `a[i, j]`: `a , i , j`. The
    object of a member operator is the first operand, never the receiver.
    Postfix `++`/`--` do not show the dummy `int`. Operand tokens are as
    written, parentheses included, taken with `cp_pristine_tokens`; an
    operand that itself contains an annotated operator or a macro call is
    passed unexpanded. A **rewritten candidate** (`a != b` from an
    annotated `operator==`, reversed operands, `<=>`) is an error, not an
    expansion.
11. **Operator form in templates.** For a type-dependent operator
    expression the parser records where the operands' tokens are (four
    token pointers per expression, in a side table keyed by the
    expression node; no token copy) and `tsubst_expr` arms the slot for
    such nodes; selection and expansion happen at instantiation with the
    same late parse as 9. Partially instantiated copies of the node
    inherit the entry.
12. **Errors are reported by the macro throwing**
    (`throw std::meta::exception("text", ^^fn)`): "uncaught exception of
    type 'std::meta::exception'; 'what()': 'text'" at the throw, with
    "in expansion of macro 'name'" notes. Nothing new was added for this.

### Cost of receiver chains

Each receiver-form stage gets the token text of everything left of its
dot, and that text is parsed (and its macros expanded) again inside the
stage's expansion; the parser has also parsed it once before reaching the
dot. The work grows exponentially with the number of stages. Measured:
`xs.stream!{}` + n times `.map!{ v => v + 1 }` + `.collect<std::vector>!{}`
from macro-expr-template-id-stream.C, `-fsyntax-only`, the -O0 compiler,
user time / peak memory:

    n=0   6.9 s  154 MB   (headers and macros only)
    n=2   9.3 s  164 MB
    n=4  17.0 s  197 MB
    n=6  36.0 s  336 MB
    n=8  81.7 s  892 MB

i.e. the time above the baseline is 2.4, 10, 29, 75 s: about x1.6 to x2
per added stage.

### What M6 and X2 can reuse

- Late parse: `cp_late_parse_expression (seq, loc, name, parms, targs)`
  shows the whole recipe (materialize, fresh `cp_parser` on
  `injection_parser_frames`, `late_bind_template_parms`,
  `late_parse_depth` for capture proxies). M6 (literals in templates,
  consteval-block injection at class-template instantiation) needs the
  same three pieces with a statement or member parse instead of
  `cp_parser_expression`.
- `late_macro_table` + a tree node carrying an index is the pattern for
  "tokens that wait for instantiation"; `tsubst_expr`'s `MACRO_EXPR_CALL`
  case shows the partial-instantiation rebuild.
- X2 (`class(metafn) Name { }`): `cp_pristine_tokens` for the written
  body, `cp_macro_evaluate` to call a function with token sequences and
  get a sequence back, `cp_materialize_injection` + push lexer to parse
  the result.

## Follow-up 2026-12-01: member first, qualified macro names, token sequence variables

Three user decisions on top of M7/M8. Tests: `receiver-member-first.C`,
`receiver-qualified.C`, `seq-var-basic.C`, `seq-var-neg.C`.

### 1. Member first for `obj.name!(...)` / `obj->name!(...)`

(Superseded on 2026-12-02 by "macros only": see the round of that date.
What follows is the rule of 2026-12-01.)

This replaces decision 2 of M8 and the receiver part of decision 1.

(a) If the class of `obj` (for `->`: of what `obj->` gives), or a base,
    has a member named `name` (any kind of member; `lookup_member`), the
    call takes the member path: overload resolution among the member
    functions as `obj.name(args)`; an annotated one selected is an
    expression macro, an unannotated one is the error "'name!' selects X,
    which is not an expression macro", a data member is "member 'C::name'
    is not a macro". Nothing else is tried: not viable, or arguments that
    are not expressions, are errors even if a raw-token macro `name` is
    visible. A member function that is itself a raw-token macro function
    (`static consteval seq raw(seq, seq)`) is on this path too and so an
    error after a dot; it is still a macro as `C::raw!(...)`.
(b) Otherwise a raw-token macro `name` found by unqualified lookup (M7).
(c) Otherwise the free annotated functions by unqualified lookup plus
    ADL, as `name(obj, args...)`.
A receiver that is not of class type goes to (b), (c).

Where: `cp_macro_object_has_member` (parser.cc) is asked in
`cp_parser_macro_call` before the path is chosen; the object is the
postfix-expression the parser already has at the dot, so nothing is
parsed twice for the decision. In statement position
(`cp_parser_receiver_macro_in_place`) the token scan still proposes the
first dot whose name is a raw-token macro; the tentative parse of the
receiver now also hands back the object, and if its class has such a
member the candidate is dropped and the scan goes on with the next dot
(`a.member!().v.set!(1);` : `set`).

**Type-dependent receiver (not done as asked):** the decision is NOT
deferred when a raw-token macro `name` is visible: it is expanded at once,
as before, although the receiver's class at instantiation may have a
member `name`. Deferring would mean keeping raw argument tokens that are
not expressions (`v => v + 1`) in the template, expanding to statements
at instantiation in statement position, and parsing the arguments late
for the member path; the late parse here does expressions only. Without a
visible raw-token macro the call is deferred as before and (a) then (c)
are decided at instantiation. KNOWN_ISSUES.md 84.

### 2. Qualified macro name after the dot

`obj.ns::name!(...)`, `obj.::ns::name!(...)`, `obj->ns::name!(...)`: the
hook in `cp_parser_postfix_expression` now asks
`cp_parser_receiver_macro_p` (consume the dot and an optional `template`,
run `cp_parser_macro_call_p`, roll back), so everything
`cp_parser_macro_call` can parse as a macro name is accepted after a dot.
- The qualifier is a namespace: ordinary qualified lookup. A raw-token
  macro gets the receiver; otherwise the functions found are selected as
  `ns::name(obj, args...)`, without ADL (a qualified name never does ADL);
  a non-function is "'name' is not a macro".
- The qualifier is a class (`obj.Base::name!(...)`): member semantics,
  selected as `obj.Base::name(args)`; "'Base' is not a base of 'T'" if it
  is not. No raw-token path.
- Statement position: the scan accepts `::`opt (namespace `::`)* name and
  looks the name up itself (`lookup_qualified_name`); a class qualifier
  is never a statement macro.
- `ns::name!(...)` without a receiver worked before for both kinds (now
  also tested in `receiver-qualified.C`).

### 3. Token sequence variables: `name!`

If `nested-name-specifier`opt `name` `!` is next and ordinary lookup of
the name finds a variable whose type is `std::meta::token_sequence`,
`name!` is replaced by the tokens of the variable's constant value
(`cxx_constant_value` of the variable, `token_seq_of_value`). Functions:
`cp_parser_seq_var_p` (shape, lookup with saved tokens, nothing consumed),
`cp_parser_seq_var`, `cp_parser_seq_var_in_place`,
`cp_parser_seq_var_expression`; the in-place tail is shared with M4
(`cp_parser_expand_in_place`). The check runs before the M4 macro check in
all four hooks, so a sequence variable followed by a bracket is never a
macro call.

Decisions (open):
1. **Positions.** Member-declaration and namespace-scope declaration: the
   tokens are parsed as member-declarations / declarations. Start of a
   statement: statements, unless the token after the `!` continues an
   expression by M7's list (`cp_token_continues_expression_p`: `.` `->`
   `(` `[` assignment operators `,` `?` `<<` `>>` `/` `%` `^` `|` `||`
   comparisons; NOT `*` `+` `-` `&` `&&`, which can start an operand), in
   which case the statement is an expression statement. A `;` after
   `name!` in these positions belongs to the expansion (M4 rule), so both
   `getter!` and `getter!;` work.
2. **In an expression the tokens are ONE expression**, parsed on their
   own (`cp_parser_expression`) and used as the primary-expression that
   the following tokens continue. So `callee!(1)` with
   `callee = ^^{ f }` is `f(1)`, `arr![1]` subscripts, `obj!.m` is member
   access (the main session's default for `name!(...)`), and
   `two! * 3` with `two = ^^{ 1 + 1 }` is `(1 + 1) * 3`. It is not token
   pasting: `1 op!` with `op = ^^{ + 1 }` is an error, and so is a
   sequence that is not a complete expression. The call `f(1)` is made
   without argument-dependent lookup (the name was resolved inside the
   expansion).
3. **`name != x`** is the comparison: the lexer makes `!=` one token.
   `name! = x` (with a space) is an assignment to the expansion.
4. **Which variables.** Any variable of that type whose value is a
   constant expression: namespace scope, local `constexpr`, static data
   members (also as `C::name!`). Not variable template specializations
   (`name<int>!`), not data members through an object, not function
   calls (`f()!`).
5. **Templates.** A sequence whose value does not depend on a template
   parameter expands when the template is parsed. If the variable's type
   or value is dependent: error "'name!': the value of 'name' depends on
   a template parameter; expanding a token sequence variable at
   instantiation is not implemented".
6. **Empty sequence**: fine in statement and declaration positions, an
   error in an expression.

### Chain-length measurement after change 1

Same inputs as in M8 (`xs.stream!{}` + n times `.map!{ v => v + 1 }` +
`.collect<std::vector>!{}`, `-fsyntax-only`, the -O0 compiler), user
time / peak memory:

    n=0   6.7 s  154 MB
    n=2   7.2 s  164 MB
    n=4   9.6 s  197 MB
    n=6  21.6 s  336 MB
    n=8  43.7 s  892 MB

Peak memory is the same as before the change to the megabyte: the member
check uses the object the parser already has and adds no parse, so the
growth is unchanged (still about x2 per added stage at the top end). The
times are lower than the M8 table (82 s for n=8) only because that one
was taken while other builds were running on the machine; user time here
is not reproducible to better than a factor of two under load, the memory
figures are.

## Round 2026-12-01 b: parse cache, operator operands, template-id rule, complexity

Decided by the user on 2026-12-01; code in `cp/parser.cc` unless said.

### 1. Parse cache

Problem: a receiver (`a.f!()` in `a.f!().g!()`), an argument of an
expression macro and an operand of an operator-form macro are parsed
before the macro is evaluated, and their tokens are parsed again when
the expansion pastes them. For chains that is two parses per stage,
2^n in total.

What happens now:

- The macro still gets plain tokens. `receiver` and `args` are ordinary
  token sequences: size, indexing, `subseq`, `split_commas`, `stringize`,
  `source_text_of`, equality are unchanged.
- The call records "these tokens were parsed as this expression"
  (`macro_parsed_piece`, list `macro_parsed_pieces`, filled by
  `cp_macro_note_parsed`): the receiver with the parsed object
  (`cp_parser_macro_call`, also for raw-token macros; the statement form
  through `cp_parser_macro_call_in_place`), each argument of an
  expression macro with its parsed initializer-clause, both operands of
  the operator form (`cp_parser_operator_macro`; for a subscript the
  object and, if there is exactly one index, the index), and the same at
  instantiation for dependent calls (`cp_macro_expr_instantiate` with the
  substituted object and arguments, `cp_operator_macro_instantiate` with
  the substituted operands; `late_macro_entry::arg_toks` keeps the
  tokens of each argument).
- `cp_materialize_injection` looks in the expansion for the first place
  where the tokens of such a piece appear whole and in order (same
  locations, kinds and values). There the first token becomes a
  `CPP_PREPARSED_EXPR` whose value is a `TREE_VEC` (the piece's tokens as
  a `TOKEN_SEQ`, the expression, `current_function_decl`, and whether the
  context was unevaluated / in a template); the other tokens of the run
  are marked purged. The pristine copy of the buffer keeps the original
  tokens, so a receiver taken from an expansion is tokens again.
- `cp_parser_primary_expression` returns the expression for such a token
  if the function and the kind of context are the same as where it was
  parsed; otherwise (a lambda in the expansion, `sizeof`, `noexcept`,
  `requires`) it parses the piece's tokens there.
- A raw-token macro argument list or a token sequence literal that
  swallows such a token gets the original tokens
  (`cp_parser_macro_args`, `cp_parser_token_sequence`).

Identity is by tokens, not by how the macro produced them: a receiver
taken apart with `subseq` and put together again in the same order is
the same run and uses the cache; any other arrangement is ordinary
tokens.

Rules that follow (decided: this is the intended meaning):

- **A piece used whole means what it meant at the call.** It is one
  operand: `twice_bad!(1 + 2)` with the expansion `\(args) * 2` is
  `(1 + 2) * 2` (was `1 + 2 * 2`), and names in it are the ones visible
  at the call even if the expansion declares the same name around it
  (parse-cache-receiver-1.C `shadow`). An expression macro with one
  argument that pastes `args` whole therefore needs no parentheses; a
  raw-token macro (whose arguments are never parsed) still does.
- **The first parse may do anything** (user decision): the arguments of
  an expression macro are parsed in an ordinary evaluated context
  (before: unevaluated outside templates). If the expansion does not use
  an argument whole, what that parse did stays (lambda closure types,
  instantiations, captures in an enclosing lambda, odr-uses). The user
  keeps arguments free of such effects or accepts them.
- **Used more than once**: the first whole occurrence in the expansion
  uses the cached expression; each further one is also a single
  `CPP_PREPARSED_EXPR` token, but without an expression, and its tokens
  are parsed again where it stands as one operand. So the operand is
  evaluated once per occurrence, like pasted text, and is one operand
  everywhere.
- **In a lambda (or any other function) in the expansion**, in `sizeof`
  or `noexcept`: the tokens are parsed again there, as one operand, so
  captures work; names are then looked up there.
- **Not cached**: a piece of one token (cheap, and it may be meant as a
  name: `\(obj).\(args)`); an expression that is an overload set, a
  member function reference, a braced list, a pack expansion or of
  unknown type; an occurrence right after `.`, `->`, `::` or `^^`, right
  before `::`, or as the whole operand of `decltype( )` (which
  distinguishes `x.m` from `(x.m)`); several subscript indices; a
  dependent call whose argument count changes at instantiation (packs).
- Templates: a non-dependent call in a template caches the template
  trees and uses them in the same template; a dependent call is expanded
  at instantiation with the substituted operands as the cache.

### 2. Operator form: operands as receiver and args

`a @ b`, `a @= b`, `a = b`, `a[i]`: the tokens of `a` are `receiver`,
the tokens of `b` (or everything between the brackets, commas included)
are `args`; `@a`, `a++`, `a--`: the operand is `receiver`, `args` is
empty. The same for member and non-member operators. Prefix and postfix
`++`/`--` are different declarations and can carry different
implementations; one implementation shared by both cannot tell which
was written (there was no such mechanism before either).
`cp_operator_macro_tokens` is gone.

### 3. `name < ... > ! (` needs a template name

`cp_macro_name_bang (t, unqualified_p)`: for an unqualified name that is
not after `.` or `->`, `<` starts a template argument list only if
ordinary lookup does not find a variable, parameter, non-static data
member or enumerator (anything else, also nothing, keeps the old shape
rule, as C++ does for `f<int>(x)` with an undeclared `f`). `a < b > !(c)`
with a variable `a` is `(a < b) > (!c)`. The entry points
(`cp_parser_macro_call_p (parser, true)`) apply the rule; the calls that
only locate the `!` of a call already recognised do not.

### 4. Static member raw-token macro after a dot

Was an error with its own message in this round; since 2026-12-02 it is
a member macro called with the object as the receiver (next round).

### 5. Token sequence stores: appending in a loop

`s += piece` and `s = ^^{ \(s) piece }` copied all of `s` each time. A
`TOKEN_SEQ` is now either a vector of its own (`TOKEN_SEQ_TOKENS_RAW`)
or the first `TOKEN_SEQ_LEN` tokens of a shared growable `token_store`
(`cp-tree.h`). `__builtin_token_concat` and a literal that starts with
an interpolated sequence append to the store of the left sequence when
that sequence is all of the store (`token_seq_store_for_append`) and
return a new node for the longer prefix; the old node stays valid and
gets a copy of its own when it is read after the store has grown
(`token_seq_tokens`, which is what `TOKEN_SEQ_TOKENS` now calls). Do
not keep the vector returned by `TOKEN_SEQ_TOKENS` across a
concatenation.

### 6. Measurements

Chain (`xs.stream!{}` + n times `.map!{ v => v + 1 }` +
`.collect<std::vector>!{}`, `-fsyntax-only`, -O0 compiler), user time /
peak memory. "before" is the same compiler with the cache switched off
(a temporary environment check, removed again):

           before               after
    n=0    4.3 s   155 MB       3.0 s  155 MB   (headers and macros only)
    n=2    4.6 s   164 MB       3.3 s  160 MB
    n=4    5.2 s   198 MB       3.6 s  167 MB
    n=6   11.0 s   337 MB       4.0 s  173 MB
    n=8   54.2 s   893 MB       4.3 s  179 MB
    n=16      -                 5.8 s  203 MB
    n=32      -                 8.5 s  254 MB
    n=64      -                14.4 s  358 MB

Memory is reproducible to the megabyte, user time only to about a factor
of 1.5 (other builds were running; the "after" column is the quietest of
three runs, others gave 3.7 to 4.8 s for n=0 and 13.9 to 23.6 s for
n=64). After the change a stage costs about 3.2 MB and 0.17 s, most of it
the instantiation of the range adaptors. The whole of
macro-expr-template-id-stream.C (chains of at most four stages):
208 MB before, 187 MB after, about 4.8 s.

Complexity audit (scripts in `/opt/p3294/scratch/perf`: `gen.py KIND N`,
`run.sh`; N = 4000 / 16000 / 64000):

    operation (per N)                    before: 4k / 16k / 64k     after: 4k / 16k / 64k
    s += piece, N times                  0.4 / 7.6 / killed (>31 GB)   0.2 / 0.7 / 2.6    fixed (store)
    s = ^^{ \(s) piece }, N times         1.0 / 5.3 / killed           0.2 / 0.6 / 2.3    fixed (store)
    s[i] for all i                       0.5 / 1.8 / 6.6              0.4 / 1.3 / 5.3    linear
    for (auto t : s)                     0.7 / 3.2 / 19.6             0.5 / 1.9 / 7.5    fixed (equality)
    s.subseq(i, 2) for all i             (1.6) / (1.6) / 5.5          0.4 / 1.4 / 5.2    linear
    split_commas, N/4 pieces             0.6 / 3.8 / 19.9             0.5 / 1.9 / 7.3    fixed (equality)
    s == t, N tokens                     0 / 0 / 0                    0 / 0 / 0          linear, tiny
    stringize, N tokens                  0.3 / 1.1 / 5.5              0.3 / 1.1 / 4.6    about linear
    source_text_of, N tokens             ICE on one long line (KNOWN_ISSUES 98); 0.2 / 1.1 / 4.6 on lines of 40 tokens
    one expansion of N/3 statements      0 / 0.7 / killed             0.1 / 0.2 / 0.9    fixed (was the += loop)
    N/8 macro calls in a row             0 / 0.4 / 1.6                0.1 / 0.2 / 1.2    linear
    N/8 macro calls in one expansion     0.2 / 0.8 / 5.7              0.1 / 0.4 / 1.7    fixed (was the += loop)
    N/8 queue_injection in one block     0.3 / 0.7 / 1.4              0.1 / 0.3 / 1.1    linear
    macro call nested N/8 deep in args   0.4 / 1.6 / 14.3             0.2 / 0.9 / 12.8   quadratic, left (KNOWN_ISSUES 99)
    N/8 expression macro calls           0.4 / 2.0 / 4.8              0.2 / 0.6 / 2.0    linear

Numbers are user seconds above the `#include <meta>` baseline of the
same run (2.1 s before, 1.9 s after; the first two "before" rows were
taken under load with a baseline of 5.8 s). They include building the
input where the test has to (for example the N-token literal). What
changed:

- `+=` / leading interpolation: the token store of section 5.
- Range-for and `split_commas`: every call of a consteval function with
  a token sequence passed by value made the constant evaluator's call
  cache compare the whole sequence with the argument of the earlier
  calls (`cp_tree_equal` -> `token_seqs_equal_p`), O(N) per call.
  `token_seqs_equal_p` now returns at once for the same node or the same
  vector, and `iterative_hash_template_arg` hashes a token sequence by
  its length and first eight tokens (`token_seq_hash`) instead of giving
  every sequence the same hash.
- Looked at and left: `s[i]`, `subseq` and one `split_commas` piece copy
  only the tokens they return; `cp_materialize_injection` is one pass
  (plus, per cached operand, one scan of the expansion for its first
  token's location); `cp_pristine_tokens` finds the main buffer first
  and otherwise walks the injected buffers from the newest; a pushed
  lexer per expansion is O(1); stringize is one pass.

## Round 2026-12-02: `!` matches macros only; dependent receivers wait for instantiation

User decisions of 2026-12-02. They replace "member first" of 2026-12-01
and the rule that a visible raw-token macro is expanded at the template
definition. Tests: `receiver-macros-only.C` (run),
`receiver-macros-only-neg.C`.

### 1. The rule for `obj.name!(...)` / `obj->name!(...)`

`!` only ever matches macros. Ordinary member functions and data members
named `name` take no part, as if they were not there.

1. The class of `obj` and its bases: the members named `name` that are
   macros, which are
   (a) member functions annotated `[[=std::meta::macro_expr(^^impl)]]`,
   (b) static consteval member functions with the raw-token shape
       `(token_sequence receiver, token_sequence args, defaulted...)`
       (`cp_raw_macro_member_p`).
   If there are any, they are used and nothing else is looked at: a
   raw-token member macro is evaluated with `receiver` = the tokens of
   the object (the parse cache applies); annotated members go through
   overload resolution among the annotated members only, and a failure
   is an error. Both kinds under one name in one class is an error
   ("'C' has both a raw-token macro and expression macros named 'm'").
2. Otherwise the enclosing scopes, as before: a raw-token macro found by
   unqualified lookup; otherwise the annotated free functions by
   unqualified lookup and ADL, called as `name(obj, args...)`.

A receiver that is not of class type goes straight to 2. `obj.ns::name!()`
is unchanged. `obj.Base::name!()` looks only in `Base`, with the same
filter ("'Base' has no member macro named 'g'"). `C::m!()` is unchanged
(empty receiver).

Code: `cp_macro_object_macros` (replaces `cp_macro_object_has_member`)
does the member lookup and returns the annotated functions and the raw
macro separately; `cp_macro_expr_select` takes the annotated members as
its candidate set; `cp_parser_receiver_macro_in_place` (statement
position) parses the receiver tentatively and asks
`cp_macro_object_macros` before it treats the call as a statement macro.

Consequences: `std::vector<int> v; v.size!()` with a raw-token macro
`size` in scope expands the macro; a class with an annotated `debug`
wins over a global raw-token `debug`; `c.m!()` with a static raw-token
member `m` passes `c` as the receiver. The errors "'name!' selects ...,
which is not an expression macro" and "member ... is not a macro" no
longer occur for these calls; they became "macro 'name' has not been
declared" where no macro is in scope.

### 2. Type-dependent receiver: everything at instantiation

Rule (user): a macro call in a template follows the logic of
hand-written code; whatever an ordinary call would resolve at
instantiation, the macro call resolves at instantiation.

With a type-dependent object expression and an unqualified `name`,
`cp_parser_macro_call` looks nothing up and parses nothing: it collects
the argument tokens as written and makes a `MACRO_EXPR_CALL` whose
`late_macro_entry` has `raw_args_p` (receiver tokens, argument tokens,
the unqualified lookup result of `name` at the definition,
`current_template_parms`). `cp_macro_expr_instantiate` then applies the
rule of section 1 to the substituted object:

- raw-token macro (member or of the enclosing scope): evaluate it and
  parse the result with `cp_late_parse_expression`, the M8 late-parse
  machinery, as one expression;
- otherwise parse the argument tokens as initializer-clauses (mode 2 of
  `cp_late_parse_expression`, noting them for the parse cache), select
  among the annotated members or free functions, expand.

Statement position: `cp_parser_macro_call_in_place` turns such a call
into an expression statement (`finish_expr_stmt` of the
`MACRO_EXPR_CALL`), marked `stmt_p`, with the `;` after it kept as a
token. At instantiation a raw-token macro's expansion is parsed as
statements (mode 1: `cp_parser_statement_seq_opt`, with the recorded `;`
appended, and with the parser's `in_statement` /
`in_switch_statement_p` of the call so that `break`, `continue` and
`case` are accepted) and the call's value is `void_node`; an expression
macro gives an ordinary expression statement.

A receiver that is not type-dependent is decided and expanded at the
definition, as before, also inside a template. Calls of expression
macros whose selection depends on template parameters and operator-form
calls with dependent operands were deferred already (M8).

Works deferred: expression and statement position, lambdas (implicit
captures named only in the arguments), generic lambdas, members of class
templates (`held.m!()`, `this->m!()`), `->`, namespace- and
class-qualified names, `break`/`continue`/`case` in the expansion.

What cannot be deferred (KNOWN_ISSUES 101 to 104): a deferred call is a
closed unit, one expression or whole statements. Declarations it makes
are not visible to the rest of the template; an expansion that is only
part of an expression or the start of a statement is an error; checks
made on the template definition (missing `return` in a constexpr
function) do not see the expansion; the raw-token macro of the
enclosing scopes is found at the definition.

### 3. Tests changed for the rule

- `receiver-member-first.C`: `p.debug!()` (data member), `p.size!()`
  (unannotated member function), `p.raw!()` (raw-token member) were
  errors and are now 100, 3 and 7; `raw_in_template(w)` is 2 (member
  macro at instantiation), was 100.
- `receiver-lookup.C`: `hm.twice!()` expands the raw-token macro (its
  expansion `hm * 2` is the error now); `hm.get_v!()` is 5;
  `(*this).half!()` and `Own{8}.half!()` are 4.
- `receiver-neg-forms.C`: `s.own!()` and `s.S::own!()` expand the member
  macro (error in the expansion); `s.member_fn!()`, `s.v!()` are "macro
  ... has not been declared"; `s.S!()` is "'S' is not a macro".
- `receiver-qualified.C`: `d.Base::raw!()` is 9.
- `receiver-in-template.C`: the calls expand at instantiation; nothing
  is diagnosed in a template that is not instantiated.
- `macro-expr-dependent.C`: `which(HasDebug2{})` takes the member macro
  (1), a type without the member the raw-token macro (1005);
  `t.debug!("hi")` with an ordinary member `debug`: "macro 'debug' has
  not been declared".
- `macro-expr-neg-use.C`: `s.value!()`: "macro 'value' has not been
  declared".
- `macro-member-raw-neg.C`: removed (the call is valid now).
- `macro-expr-path-selection.C`: unchanged.
