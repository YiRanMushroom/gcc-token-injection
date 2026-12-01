# Token injection: implementation notes

Experimental implementation of token sequences on GCC trunk. The target was
P3294R2 when the work started and became P4380R1 "Token Sequence Injection"
during milestone M1. This file records where the papers are unclear, where
this implementation differs from them, and why. Problems that are known and
not fixed are in `KNOWN_ISSUES.md`.

Flag: `-ftoken-injection`. It implies `-freflection` (so it needs
`-std=c++26`) and defines `__cpp_impl_token_injection=202410L`.

Sections, newest first: X1 (token reflections, a project extension with its
own flag `-ftoken-reflections`), M2, M1.

## X1: token reflections (project extension)

Not in P4380R1. Plan §3.3, with the changes listed under "Decisions".

Flag: `-ftoken-reflections`. It implies `-ftoken-injection` (and so
`-freflection`) and defines `__cpp_impl_token_reflections=202611L`. Without
the flag the names below do not exist in `<meta>`.

### What exists

| Function (`std::meta`, all `consteval`) | Argument | Result |
|---|---|---|
| `default_argument_of(info)` -> `token_sequence` | function parameter | the tokens after the `=` |
| `default_initializer_of(info)` -> `token_sequence` | non-static data member | `= e` gives `e`; `{ ... }` gives the braces and their contents |
| `function_body_of(info)` -> `info` | function, function template, constructor, destructor, lambda call operator | a reflection of the function-body (a new kind of reflection, see below) |
| `is_function_body(info)` -> `bool` | anything | whether it is such a reflection |
| `body_tokens_of(info)` -> `token_sequence` | function-body reflection | the compound-statement with its outer braces; for a function-try-block `try { ... } catch ... { ... }` whole, without the ctor-initializer |
| `class_definition_of(info)` -> `info` | class type, class template, specialization, union | a reflection of the class definition (a second new kind of reflection) |
| `is_class_definition(info)` -> `bool` | anything | whether it is such a reflection |
| `member_specification_tokens_of(info)` -> `token_sequence` | class-definition reflection | the tokens between the braces of the class definition, without the braces; empty for `struct E {};` |
| `base_clause_tokens_of(info)` -> `token_sequence` | class-definition reflection | the base-clause as written, without the leading `:` (`public Base, private Mixin<T>`); empty when there is none |
| `class_key_of(info)` -> `class_key` (`enum class class_key { class_, struct_, union_ }`) | class-definition reflection | the class-key the definition was written with |
| `member_initializers_of(info)` -> `vector<pair<info, token_sequence>>` | function-body reflection | one entry per mem-initializer in source order: what is initialized, and the initializer tokens with their `( )` or `{ }`; empty when there is no ctor-initializer |

Example: for `int compute(int x, int y = 10) { int r = x * y; return r + 1; }`,
`stringize(body_tokens_of(function_body_of(^^compute)))` is
`{ int r = x * y; return r + 1; }`,
`display_string_of(function_body_of(^^compute))` is
`<function-body of int compute(int, int)>`
and `stringize(default_argument_of(parameters_of(^^compute)[1]))` is `10`.
For `S(int x) : Base(x), a{x + 1} { }` the entries are `(^^Base, ^^{ (x) })`
and `(^^S::a, ^^{ {x + 1} })`.

The tokens are those of translation phase 7 as GCC's C++ lexer produces
them: macros expanded, comments gone, and with the properties of every
other token sequence in this implementation (number spellings lost, adjacent
string literals not concatenated; see "Equality" under M1). They are the
tokens as written, not the ones the parser leaves behind: `std::pair<int,
int>(1, 2)` is 13 tokens, not one `CPP_TEMPLATE_ID`.

There is no injection in this tree yet, so the tests compare with literals,
use `size()` and `[]`, and print with `stringize` / `__report_tokens`.

### Representation, and where tokens are saved

- **One copy of the whole main token buffer.** With the flag,
  `cp_lexer_new_main` copies the main lexer's buffer once lexing is done
  (`token_refl_pristine`, a GC root in `parser.cc`). The parser never sees
  the copy, so it is never rewritten (`CPP_TEMPLATE_ID`,
  `CPP_NESTED_NAME_SPECIFIER`, `CPP_DECLTYPE`, `CPP_PREPARSED_EXPR`,
  `purged_p`, the `$name` rewriting of M2) and it outlives
  `cp_parser_translation_unit`, which frees the buffer the parser used.
- **A part of a declaration is a pair of indices into that copy**, not a
  copy of its own. Two GC hash maps keyed by the declaration hold
  `TREE_LIST (first, last)`: `token_refl_ranges` (`PARM_DECL` -> default
  argument, `FIELD_DECL` -> default member initializer, `FUNCTION_DECL` ->
  body) and `token_refl_minit_ranges` (constructor -> mem-initializer-list).
  A third map, `token_refl_minit_entries`, has for a constructor one
  `TREE_LIST` node per mem-initializer: purpose = the `FIELD_DECL`, the
  base class type, the constructor itself as a marker for a delegation, or
  a dependent base type or `TYPE_PACK_EXPANSION` (resolved at the query),
  or null; value = the range of the initializer, where the whole
  mem-initializer starts and whether `...` follows.
  A fourth, `token_refl_delegation_targets`, maps a delegating constructor
  to the constructor it calls.
  A `TOKEN_SEQ` is only built when a metafunction asks
  (`token_reflection_of`, `token_reflection_mem_initializers`), by copying
  the range out of the pristine buffer.
- **A function-body reflection** is a `REFLECT_EXPR` of the new kind
  `REFLECT_FUNCTION_BODY` whose handle is the `FUNCTION_DECL` (or the
  `TEMPLATE_DECL` when the function template itself was asked). Nothing
  new is allocated for it, and equality is the existing comparison of kind
  and handle.
- Why not a copy per declaration before it is parsed, as the plan suggests:
  it needs a scan for the end of each construct before parsing it
  (out-of-class bodies, namespace-scope default arguments), in the
  tentative-parsing paths too, and it copies every function body of every
  header whether or not anyone asks. With the whole-buffer copy the parser
  only notes `lexer->next_token` before and after parsing a construct, and
  the late-parsed constructs (`cp_token_cache` of in-class bodies, default
  arguments and NSDMIs) need nothing special, because a cache holds
  pointers into the main buffer and a pointer converts to an index.
- Where the ranges are recorded (all in `parser.cc`, all a few lines):
  - default argument: `cp_parser_parameter_declaration` stores the range in
    two new fields of `cp_parameter_declarator` (`defarg_tok_first`,
    `defarg_tok_last`); `cp_parser_parameter_declaration_list` records it
    for the `PARM_DECL`. This one path covers both the directly parsed and
    the cached (`cp_parser_cache_defarg`) case.
  - default member initializer: `cp_parser_member_declaration`, after
    `grokfield` / `grokbitfield`, from the `DEFPARSE_TOKENS` of the
    `DEFERRED_PARSE`.
  - mem-initializer-list: `cp_parser_ctor_initializer_opt` (the range of
    the list) and the loop in `cp_parser_mem_initializer_list` (one entry
    per mem-initializer, from what `cp_parser_mem_initializer` /
    `expand_member_init` returned for it).
  - delegation target: `perform_target_ctor` in `init.cc`, after
    `build_aggr_init`, looks in the built initialization for the call to a
    constructor of the class and records its callee (the abstract
    constructor when the callee is a clone).
  - function body: `cp_parser_function_definition_after_declarator` (direct
    and late-parsed definitions both come through here) and
    `cp_parser_lambda_body`. The recorded range is everything that function
    parsed: `{ ... }`, `: inits { ... }` or `try ... handlers`; the query
    trims it.
- Redeclarations: `duplicate_decls` keeps the `PARM_DECL`s of one of the
  two declarations, so `merge_token_reflections` (called from both the
  template and the non-template path of `duplicate_decls`) copies the
  entries between corresponding parameters, in both directions.
  `maybe_update_function_parm` (existing reflection code) handles a
  reflection of a parameter that was taken before the definition.
- Templates: a query on a specialization walks to the pattern
  (`token_refl_more_general`: `DECL_TI_TEMPLATE` -> `DECL_TEMPLATE_RESULT`,
  once more for a member template of a class template instantiation, and
  the pattern `FIELD_DECL` an instantiated field with an NSDMI points at).
  A parameter is found by its position in the pattern's parameter list. The
  call operator of a lambda in a template has no such link, so
  `tsubst_lambda_expr` copies the entry (`copy_token_reflections`).
- Library and metafunction chain: `function_body_of` and
  `is_function_body` are metafunctions directly; the others go through the
  internal `std::meta::__default_argument_tokens`,
  `__default_initializer_tokens`, `__body_tokens` (`info` -> `info` of kind
  `REFLECT_TOKENS`) and `__member_initializers` (`info` -> `vector<info>`,
  alternating entity and tokens) in `metafns.gperf`, evaluated by
  `eval_token_reflection` in `reflect.cc`, which throws like every other
  metafunction. `<meta>` wraps the results in `token_sequence` and builds
  the vector of pairs. They are metafunctions and not `__builtin_token_*`
  builtins because only the metafunction path can throw
  `std::meta::exception`.
- **Every other metafunction sees a body reflection as something that is
  nothing**: `process_metafunction` replaces the handle of a body
  reflection argument by an empty `TOKEN_SEQ` node unless the metafunction
  is `body_tokens_of`, `member_initializers_of`, `is_function_body` or
  `(u8)display_string_of`. So `is_function(body)`, `is_type(body)`,
  `has_identifier(body)` ... are false and the ones that require an entity
  throw, instead of treating the body as its function. `splice` rejects it
  ("cannot splice a reflection of a function body"). It can be a template
  argument; it mangles as `fb` + the encoding of the function (project
  invention, like everything here).

### Class definitions

Same design as function bodies.

- **Recording**: `cp_parser_class_specifier` notes `lexer->next_token`
  before and after `cp_parser_member_specification_opt` and records the
  pair in `token_refl_ranges` under the class type (main variant). Member
  function bodies, default arguments and NSDMIs inside are late-parsed
  from caches that point into the same buffer, so the range is simply
  everything between the braces. Nested, local, out-of-line
  (`struct A::B { }`) classes, unions, partial and explicit
  specializations all come through this one place.
- **Reflection**: kind `REFLECT_CLASS_DEFINITION`, handle = the class
  type that was asked (for a class template, the type of its pattern).
  Equality is per class: `Box<int>`, `Box<long>` and `Box` have three
  different definition reflections with equal tokens, as for bodies.
  An alias of a class gives the definition of the class.
- **From a specialization to the definition** (`class_definition_pattern`
  in `pt.cc`, used by `token_reflection_of` kind 5): a type with its own
  recorded range (explicit specialization, the partial specialization
  type) is used directly; otherwise the selected partial specialization
  (`most_specialized_partial_spec`, the function `instantiate_class_template`
  uses) or else the template's pattern; for a member class or member class
  template of a specialization one step further to the general template.
  `class_definition_of` calls `complete_type` on a non-dependent argument
  first, so the class is instantiated (as most type queries of `<meta>`
  do) and the choice of partial specialization is the one the
  instantiation made.
- **Throws** ("reflection does not represent a class" / "class has no
  definition written in this translation unit"): non-classes, enums,
  alias templates, closure types, declared-only classes and templates,
  a declared-only explicit specialization, a class inside its own
  definition (the range is recorded at the closing brace), a class made
  by `define_aggregate` (and, after the merge, by injection: KNOWN_ISSUES
  item 27 applies). `member_specification_tokens_of` throws "reflection
  does not represent a class definition" for anything else.
- **Other metafunctions** see it like a body reflection (handle replaced,
  so predicates are false and `identifier_of` throws); splice is an error
  ("cannot splice a reflection of a class definition");
  `display_string_of` is `<class-definition of Plain>`; as a template
  argument it mangles as `cd` + the type.
- **Unions work** (same parser path, nothing extra). Enums are out of
  scope.
- **Base-clause** (`base_clause_tokens_of`, user decision 2026-12-01):
  `cp_parser_class_head` records the tokens from after the `:` to the end
  of `cp_parser_base_clause` under the class type, in
  `token_refl_minit_ranges` (the map that has the mem-initializer-lists of
  constructors; the keys cannot collide). The query finds the definition
  exactly as for the member-specification (own / selected partial
  specialization / primary) and returns that definition's base-clause, or
  the empty sequence when it has none. Same argument kind and same
  exception as `member_specification_tokens_of`. The tokens are as
  written: access specifiers, `virtual`, attributes, nested-name-
  specifiers, and for a template the dependent names and pack expansions
  of the pattern (`Tmpl<int, A, B>` gives `Mixin<T>, Bs...`, not
  `Mixin<int>, A, B`; the resolved bases are `bases_of`).
- **Class-key** (`class_key_of`, user decision 2026-12-01): nothing new is
  recorded. `token_reflection_class_key` finds the definition as for the
  member-specification and reads it off that type: `UNION_TYPE` gives
  `union_`, else `CLASSTYPE_DECLARED_CLASS`, which `cp_parser_class_head`
  sets from the key of the definition (not of an earlier `struct X;` /
  `class X;`). Because the walk ends at the type whose definition was
  written, a partial or explicit specialization with another key than the
  primary gives its own key (tested: `struct Tmpl`, `class Tmpl<T*>`,
  `class Tmpl<long>`). The metafunction is `__class_key(info) -> size_t`
  and `<meta>` casts to the enum. Same argument kind and exception as
  `member_specification_tokens_of`.
- The rest of the class-head (attributes, name, `final`) is not part of
  any result and not available as tokens.

### Decisions

1. **The body is a reflection, its tokens a separate query** (user
   decision, replaces the first design where `function_body_of` returned
   the tokens between the braces). `body_tokens_of` includes the outer
   braces, so the result goes straight after a declarator:
   `^^{ int g(int x) \(body_tokens_of(function_body_of(^^f))) }`.
   `void f() {}` gives the two tokens `{ }`.
2. **Function-try-block: `try { ... } catch ... { ... }` in full, with the
   ctor-initializer cut out.** The list is available from
   `member_initializers_of`. The result starts with the keyword `try`, which
   is how a caller can tell.
3. **`function_body_of` throws for `= default`, `= delete`, pure virtual,
   declared-only and implicitly declared functions**, for anything that is
   not a function, and for a body reflection. On a function template it
   gives the body of the template's definition.
3a. **Equality: same function.** `function_body_of(^^f) ==
   function_body_of(^^f)`; the body of `twice<int>`, of `twice<double>` and
   of the template `twice` are three different reflections with equal
   `body_tokens_of`. A body is never equal to its function.
4. **`member_initializers_of`** throws for anything that is not a body
   reflection. Bodies of non-constructors and of constructors without a
   ctor-initializer give the empty vector. Entries are in source order, not
   initialization order. `first` is
   - the reflection of the non-static data member; for a constructor of a
     class template specialization the member of that specialization (found
     by name in the constructor's class), while the tokens are the
     pattern's;
   - the reflection of the base class type, when that type is not
     dependent where the mem-initializer was parsed (`TBase(2)` naming the
     base by its injected-class-name gives `^^TBase<int>`);
   - **for a delegating constructor the reflection of the target
     constructor** (user decision). It is known once the delegating
     constructor's definition has been processed: for a non-template right
     after its body, for a member of a class template only after that
     definition has been instantiated. Until then, and for a constructor
     template queried as a template, `first` is the reflection of the
     class (cheapest fallback);
   - **a dependent base and a pack expansion are resolved when the body
     is that of a constructor of a class template specialization** (user
     decision). The parser keeps the dependent type (`TBase<T>`, or the
     `TYPE_PACK_EXPANSION` of `Bases`) in the entry; the query substitutes
     the template arguments of the constructor (`DECL_TI_ARGS`, or the
     class's when the constructor is itself still a template) into it with
     `tsubst` / `tsubst_pack_expansion`. `TBase<T>(T())` in `Wrapper<int>`
     gives `(^^TBase<int>, ^^{ (T()) })`; `Bases(args)...` in
     `Mixed<A, B>` gives `(^^A, ^^{ (args) })`, `(^^B, ^^{ (args) })`, one
     entry per base in order and none for `Mixed<>`. `second` is the
     pattern's bracketed tokens, unsubstituted and without the `...`.
     **The constructor's definition is not instantiated for this**; only
     the class's template arguments are used.
   - the null reflection, with the whole mem-initializer as written
     (`Bs()...`, `TBase<T>(T())`) as `second`, only when there are no
     arguments to substitute, i.e. the constructor's class is itself
     dependent (the template pattern). No way to obtain a reflection of
     such a constructor was found (`members_of` needs a complete class
     type, and inside the template `^^Self` is dependent until
     instantiation), so this path has no test.
   An anonymous-union member named directly gives whatever
   `expand_member_init` returned for it (not tested).
5. **`default_initializer_of`**: only non-static data members (bit-fields
   included); static data members and variables throw. `= {4}` and `{4}`
   both give `{4}`.
6. **`default_argument_of`** returns the default argument written in any
   declaration seen so far (redeclarations add them). It throws for a
   parameter without one, also when `has_default_argument` is true but the
   tokens are not available (see known issues).
7. **Availability follows the point of the query**: tokens exist once the
   parser has gone over them. A default member initializer and a default
   argument are available right after their declarator; a function body
   after its closing brace, which for a member function defined in the
   class is at the end of the outermost class. Inside its own body a
   function has no body yet.
8. **Templates: the tokens of the pattern, unsubstituted**, as plain
   identifiers (`T`, not an entity token), for members of class template
   instantiations, specializations of function and member templates,
   members of partial specializations and lambdas in templates. Nothing has
   to be instantiated. An explicit specialization has its own tokens; one
   that is only declared throws.
9. **Lambdas**: the call operator of a closure type is a function like any
   other (`^^decltype(lam)::operator()`).
10. **"Written in this translation unit"** means in the main token buffer:
    the source file and everything it includes. Tokens that come from
    another buffer are not recorded and the query throws.
11. **`what()` texts**: "reflection does not represent a function parameter
    / non-static data member / function / function body", "parameter has no
    default argument written in this translation unit", "member has no
    default member initializer written in this translation unit", "function
    has no body written in this translation unit".
12. **The tests have `dg-options "-std=c++26 -ftoken-reflections"`** and a
    plain `dg-do compile`; a `target c++26` selector together with `-std=`
    in `dg-options` makes the g++ harness report the test unsupported.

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
