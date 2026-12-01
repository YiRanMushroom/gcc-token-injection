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
| consteval block in a template that queues | parsed at instantiation (M6, below) |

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
  taken and a `sorry` was issued (M6: it is parsed, see the M6 section).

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
| consteval block lexically inside a template | GCC defers it to instantiation; a queue there is parsed at instantiation (M6). A template that is never instantiated queues nothing |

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

## M6: injection during template instantiation

Branch `m6-templates`, on top of M4/M5 (`c082a3d789d`). An initial
investigation plus the basic cases; the report for the user is
`recon/m6-templates.md` in the project folder.

### What exists

| Construct | Status |
|---|---|
| `queue_injection(seq)` in a consteval block that is a member of a class template | the tokens are parsed as member declarations of each specialization when it is instantiated |
| the same in a block in a function template body (member functions of class templates, member templates, generic lambdas included) | the tokens are parsed as statements of the block being instantiated |
| `queue_injection(ns, seq)` from either | parsed at namespace scope of `ns` when the instantiation happens |
| `immediate_injection(seq)` from either | parsed during the evaluation, as outside templates |
| template parameter names in the tokens (type, non-type, template template; every enclosing level; the parameters of a partial specialization) | mean the arguments of the instantiation |
| template parameter packs, function parameter packs by name | not visible (KNOWN_ISSUES 61) |
| literals, `\(e)` with a dependent `e`, raw-token macros written in templates | worked before M6 (the literal is an ordinary expression that is substituted; a macro call expands when the template is parsed); tests added |

### Design

GCC defers every consteval block that is lexically inside a template to
instantiation (`finish_static_assert` builds a `STATIC_ASSERT` because the
call of the block's lambda is instantiation-dependent), and `tsubst_stmt`
evaluates it there. The queue and the hand-over of M3 do not involve the
parser, so `tsubst_stmt` receives the queue exactly as
`cp_parser_consteval_block` does. What M6 adds is the parsing: the main
parser is somewhere else (or gone, at end of TU), so the tokens get a
parser of their own, as `cp_inject_into_namespace` already did (the
approach of `recon/spike-late-parse.md`, "bind" scheme).

- **Class templates** (`pt.cc:instantiate_class_template`,
  `parser.cc:cp_begin_class_instantiation_injection`,
  `cp_inject_into_class_instantiation`,
  `cp_end_class_instantiation_injection`). If the pattern has a consteval
  block (a scan of `CLASSTYPE_DECL_LIST`, only with `-ftoken-injection`):
  1. before `pushclass (type)`: open a block scope and bind each template
     parameter name to its argument in it (`cp_bind_template_parms`); make
     one `cp_parser` for this instantiation, with
     `num_classes_being_defined = 1`, on `injection_parser_frames`;
  2. each time a member consteval block has been evaluated: push a lexer
     over the materialized copy on that parser and run
     `cp_parser_member_specification_opt`. Member function bodies, default
     arguments, noexcept-specifiers and default member initializers are
     queued in the parser as for any class;
  3. after `finish_struct_1` and `popclass`: run the late passes
     (`cp_parser_late_parse_class_members`, split out of
     `cp_parser_class_specifier`), then drop the parser and the scope.
  The scope chain during 2 and 3 is `... enclosing scope > block with the
  parameter names > class`, the shape GCC has for a class template being
  parsed, so the names are also found from late-parsed member function
  bodies (they re-enter the class from the block scope).
- **Function templates** (`cp_inject_into_function_instantiation`). A new
  parser per injection, `in_function_body` set; the parameter names are
  bound in the block being instantiated (once per block); then
  `cp_parser_statement_seq_opt`. The statements are added to the statement
  list `tsubst_stmt` is building. Locals, parameters and `this` are found
  because instantiation re-creates them by name.
- **Which form**: `instantiate_class_template` sets
  `consteval_block_member_p` around its call of `tsubst_stmt`; everything
  else reaching `case STATIC_ASSERT` is a statement.
- **`immediate_injection`**: `tsubst_stmt` records the block being
  evaluated (`cp_inst_block_kind`, `cp_inst_block_closure`,
  `cp_inst_block_args`); `cp_immediate_injection` uses the two functions
  above when the evaluating block is that one.
- **No garbage collection** during any of these parses and the late pass
  (`function_depth` raised), as for the namespace form.

### Decisions

| Point | Choice |
|---|---|
| What the injected declarations are | Plain members (or locals) of the specialization, like members of an explicit specialization. They have no template pattern and no `DECL_TEMPLATE_INFO`; nothing is instantiated lazily for them: an injected member function body is parsed and checked when the class is instantiated, whether it is used or not |
| A member template in injected tokens | A new template of that specialization. `check_explicit_specialization` took any template declared in a class that is an implicit instantiation for a specialization of a member template and silently dropped it; it now does that only when the class is not being defined |
| How template parameter names are found | Bound to the arguments (a `TYPE_DECL` for a type, the template for a template template parameter, a `CONST_DECL` holding the value for a non-type parameter). The tokens are parsed as non-dependent code: no `typename` / `template` disambiguators are needed, and none of the tokens is ever a template pattern |
| Partial specializations | The block of the partial specialization runs, with the partial specialization's own parameter names bound to the deduced arguments |
| Explicit specializations | Not templates: the M3 path at the definition |
| Access of injected members | The access in effect where the block was written (recorded on the `STATIC_ASSERT` with `TREE_PRIVATE` / `TREE_PROTECTED`; GCC kept no access for it). An access specifier inside injected tokens lasts until the next access-specifier written in the template (follow-up below) |
| When a block that depends on no template parameter runs | Per instantiation, like every block in a template (GCC's deferral; not changed). Its declarations are therefore never visible to the template's own code, which is checked at the definition (`template-function-template-nondependent-block.C`) |
| Name lookup in the tokens | At the point where GCC instantiates: the scope of the specialization, then the enclosing namespace as it is then. For a function template that is usually the end of the translation unit, so names declared after the template are found, and a namespace-form injection from a function template body happens only then |
| Errors in the tokens | Hard errors, with the "In instantiation of" chain and the "in token sequence injected here" note. Not a substitution failure in any context |
| Return type deduction | Works: the injected `return` statements are in the body before the instantiated function is finished (`template-variant-switch-template.C`, `decltype(auto)`), and `-Wreturn-type` is not given for the template whose body has only the block |

### Tests

`template-*.C`: 15 adapted from `tests-draft/m6` (three changed: the
macro tests expect the error at the literal with a note at the call;
`template-function-template-nondependent-block.C` asserts the decision
above instead of the draft's assumption), plus `template-basic.C`
(replaces `inject-template-sorry.C`), `template-member-templates.C`,
`template-contexts.C`, `template-immediate.C`, `template-neg.C`,
`template-variant-switch-concrete.C`, `template-variant-switch-template.C`.
The paper's §2.1 type erasure example is `template-exit-type-erasure.C`.

### What X2 `class(metafn) Name { }` on class templates can reuse

- `cp_begin_class_instantiation_injection` /
  `cp_inject_into_class_instantiation` /
  `cp_end_class_instantiation_injection` are exactly "parse these tokens as
  the members of this specialization, then the late passes". A transform
  that runs once per instantiation needs only a place in
  `instantiate_class_template` that evaluates `metafn` on the reflection of
  the prototype (instantiated or the pattern, to be decided) and passes the
  result to the middle function, instead of walking the pattern's members.
- `cp_bind_template_parms` for the parameter names; the access recording;
  the `check_explicit_specialization` change for member templates.
- Open for X2: the prototype's members would be instantiated by the normal
  walk and the generated members parsed from tokens; if the real class is
  to have only the generated ones, the walk has to target a hidden
  prototype specialization.

### Follow-up (user decisions of 2026-12-01)

Decided, no change: template parameters stay usable by name in injected
tokens; an ill-formed injection is a hard error, never a substitution
failure; a block that depends on no template parameter runs once per
instantiation (no cache: KNOWN_ISSUES 70).

- **Loop and switch context.** `cp_parser_consteval_block` records
  `parser->in_statement` and `in_switch_statement_p` of a block-scope
  consteval block in `cp_consteval_block_in_statement`;
  `finish_static_assert` stores it on the deferred `STATIC_ASSERT`
  (`STATIC_ASSERT_IN_STATEMENT`, a new field); `tsubst_stmt` puts it back
  in the global around the evaluation and the injection, and
  `cp_inject_into_function_instantiation` gives it to its parser. So
  `break`, `continue`, `case` and `default` in injected statements are
  accepted exactly where they would be at the block's position, also for
  `immediate_injection`. `break_maybe_infinite_loop` had to tolerate the
  missing loop stack (loops are not tracked for `-Wreturn-type` during
  instantiation).
- **Access-specifier left by injected tokens.** Instantiation takes the
  access of each member from its declaration, so a `private:` at the end
  of injected tokens had no effect on the pattern's following members.
  Now every access-specifier written in a class template adds a marker to
  `CLASSTYPE_DECL_LIST` (a `STATIC_ASSERT` without condition,
  `STATIC_ASSERT_ACCESS_MARKER_P`; only with `-ftoken-injection`).
  `instantiate_class_template` remembers the access in effect after a
  block if the injection changed it (`injected_access`), applies it to the
  members and nested classes that follow and to later blocks, and forgets
  it at the next marker.

### Lazy bodies of injected member functions (user decision of 2026-12-01)

`template <class T> struct W { T v; consteval { queue_injection(^^{ void
sort() { std::sort(v.begin(), v.end()); } }); } }; W<int> w;` is accepted;
`w.sort()` gives the error, headed "In injected member 'void
W<int>::sort()': required from here".

- **What waits.** When the class instantiation ends
  (`cp_end_class_instantiation_injection`), `cp_defer_injected_bodies`
  takes every member `FUNCTION_DECL` that still has
  `DECL_PENDING_INLINE_INFO` out of the parser's queue of function
  definitions and records it in `lazy_injected_bodies` (a GC'd map from
  the function to the template parameters and arguments of the class
  instantiation). The function stays what an in-class member is between
  the class body and the late parse: declared, inline, no `DECL_INITIAL`.
  Constructors and destructors included (the map is keyed by the function
  the clones were made from). Not deferred: member function templates,
  friends, functions of local classes, and the other late-parsed parts
  (default arguments, noexcept, NSDMIs), which run as before.
- **What triggers the parse** (`cp_maybe_parse_injected_body`):
  `mark_used`, at the two places where it instantiates templates: before
  the deduced-return-type check for a function with an undeduced `auto`
  or declared `constexpr`, and at the odr-use; and `do_type_instantiation`
  for an explicit instantiation definition of the class. Virtual functions
  need nothing more: `mark_vtable_entries` calls `mark_used` when the
  vtable is emitted.
- **How it is parsed.** `push_tinst_level (fn)` (for the diagnostic
  context and the "required from here" location), `push_to_top_level`,
  the namespace of the class, a block scope with the template parameter
  names bound as at class instantiation, a new parser, and
  `cp_parser_late_parsing_for_member`, the function the class's late pass
  uses; it enters the class scope itself. The buffer of injected tokens is
  never freed (M3), so the token range is still valid, and the "in token
  sequence injected here" note still appears.
- **Diagnostics.** `print_instantiation_full_context` says "In injected
  member" when the innermost level is a function without template info.
- Non-template classes are unchanged: the main parser parses injected
  bodies when the class is complete.
