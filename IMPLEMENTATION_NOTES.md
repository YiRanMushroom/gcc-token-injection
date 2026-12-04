# Token injection: implementation notes

Experimental implementation of token sequences on GCC trunk. The target was
P3294R2 when the work started and became P4380R1 "Token Sequence Injection"
during milestone M1. This file records where the papers are unclear, where
this implementation differs from them, and why. Problems that are known and
not fixed are in `KNOWN_ISSUES.md`.

Flag: `-ftoken-injection`. It implies `-freflection` (so it needs
`-std=c++26`) and defines `__cpp_impl_token_injection=202410L`.

Sections: X1 (token reflections, a project extension with its own flag
`-ftoken-reflections`) first, then M2, M1, M3, M4, M5, M7, M8, the
follow-up and the rounds 2026-12-01 b and 2026-12-02 of the mainline, then
the branches merged into the integration tree in merge order (M6, X5,
M10, X4), the integration notes, the mainline round 2026-12-02 b, and
X2 (class(metafn), flag
`-fmetaclass`) and X2 round 1, decorators, which replace the
class(metafn) syntax, the later mainline rounds, and last the lexical
macro lookup mode (`-fmacro-lookup=lexical`). The X1 section was written
on a tree without injection; see "After the integration merge" at its end.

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
`display_string_of(body_tokens_of(function_body_of(^^compute)))` is
`{ int r = x * y; return r + 1; }`,
`display_string_of(function_body_of(^^compute))` is
`<function-body of int compute(int, int)>`
and `display_string_of(default_argument_of(parameters_of(^^compute)[1]))` is `10`.
For `S(int x) : Base(x), a{x + 1} { }` the entries are `(^^Base, ^^{ (x) })`
and `(^^S::a, ^^{ {x + 1} })`.

The tokens are those of translation phase 7 as GCC's C++ lexer produces
them: macros expanded, comments gone, and with the properties of every
other token sequence in this implementation (number spellings lost, adjacent
string literals not concatenated; see "Equality" under M1). They are the
tokens as written, not the ones the parser leaves behind: `std::pair<int,
int>(1, 2)` is 13 tokens, not one `CPP_TEMPLATE_ID`.

There is no injection in this tree yet, so the tests compare with literals,
use `size()` and `[]`, and print with `display_string_of` / `__report_tokens`.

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
  item 141 applies). `member_specification_tokens_of` throws "reflection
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
     constructor** (user decision 2026-12-02, reversing "the class" of
     2026-12-01). The parser marks the entry (purpose = the delegating
     constructor). `perform_target_ctor` (`init.cc`) looks, after
     `build_aggr_init`, for the call to a constructor of the class in what
     was built and records its callee (the abstract constructor when the
     callee is a clone) in `token_refl_delegation_targets`
     (`note_delegation_target` / `delegation_target` in `parser.cc`). For
     a non-template class that has happened when the body exists. **For a
     constructor that is a specialization (member of a class template
     specialization, or a specialization of a constructor template) whose
     definition has not been instantiated, the query calls
     `instantiate_decl`** and reads the target then; errors of that
     instantiation (no matching target constructor, anything else in the
     constructor's body) are hard errors at the query, as when
     `class_definition_of` completes a class. `body_tokens_of` and
     `function_body_of` still instantiate nothing. **For a pattern** (a
     constructor template asked as a template; a constructor of an
     uninstantiated class template, if one can be reached) the query
     throws "the target of a delegating constructor of a class template
     is known only at instantiation"; the whole
     `member_initializers_of` call throws, not only that entry;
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

### After the integration merge

- With `-fproc-macro` as well, M7 already takes a snapshot of the main
  buffer (`main_pristine_tokens`); `token_refl_pristine` then points at
  the same vector instead of copying again. Neither is ever written.
- Tokens were recorded only for the main buffer until `decorators-2`;
  since then also for buffers of injected tokens (section "X2 round 1 b"
  at the end).
- `REFLECT_FUNCTION_BODY` and `REFLECT_CLASS_DEFINITION` follow M10's
  `REFLECT_DECL_SPEC` in `reflect_kind` (8 bits, 12 kinds).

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
| free functions | `id`, `str_lit`, `tokenize`, `display_string_of`, `token_kind_of`, `operator_of(token)`, `identifier_of(token)`, `punctuator_of`, `symbol_of(punctuator)` |
| types | `token_kind`, `punctuator`, `list_builder` |
| printing | `std::constexpr_print_str(display_string_of(ts))`; `__report_tokens(x)` still works |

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
| value (2026-12-04: only `wire_token` and the native interface; `\(42)` is an error) | `CPP_PREPARSED_EXPR` whose value is the constant (with its type) |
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

99999. **`token` is a class**, not "an unspecified scalar type". It is
   trivially copyable and has one `info` member. A scalar would have needed
   a new fundamental type.
100000. **Element access returns `token` by value**: `operator[]`, `front()`,
   `back()` and `*iterator`. §4.1 has `token const&`. There is no array of
   `token` objects to refer to; the tokens live in the compiler.
100001. **`begin()` / `end()` return `token_sequence::iterator`**, a random
   access iterator class (a sequence and an index), not `token const*`.
   The range is random access and sized, not contiguous.
100002. **No `data()`.** For the same reason.
100003. **`token == token` exists** (§4.1 only lists sequence comparison; `token`
   converts to `token_sequence`, and the paper's examples compare
   `poem[0] == ^^{ if }`).
100004. **`display_string_of` has an overload for `token`**; `identifier_of(token)` is
   implemented with it.
100005. **`std::constexpr_print_str`, `constexpr_warning_str`,
   `constexpr_error_str`** (P2758) are not in this GCC's library; `<meta>`
   declares them in namespace `std` when the flag is on, on top of the
   existing `__builtin_constexpr_diag`. The output is
   `note: constexpr message: <text>` at the user's call.
100006. **`token_sequence(range)` is explicit and takes any input range of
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
  ("a value of type 'T' cannot become a token"). *(Superseded 2026-12-04: see "Interpolation takes no plain values; interpolated reflections parse as a splice".)*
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
  source text after the end of the main file, but it is only lexed: no
  preprocessor macro is expanded and there are no directives (user
  decision 2026-12-02, round c; before that, macros were expanded).
  Unbalanced braces are accepted.
- `display_string_of(token_sequence)` / `display_string_of(token)` (named
  `stringize` and returning `const char*` until the round of 2026-12-02 c)
  return a `string_view` of a string literal. Spacing: a space
  where the source had whitespace, and wherever leaving it out would make
  the text lex differently; tokens made by the compiler have no whitespace
  of their own and the first token of an interpolation is spaced like the
  interpolator was. So `display_string_of(^^{ popcount(1ull) })` is
  `popcount(1ull)`. An entity token prints as `^^int`, a value token as its
  value. `tokenize(display_string_of(s)) == s` holds when `s` has only source tokens.
- A `const char*` piece must point to the start of a string literal.

Other

- `^^` and `{` may be separated by whitespace.
- The literal is a primary-expression, so `^^{ a }[0]` and
  `^^{ a }.size()` parse.
- `__report_tokens` is kept (it takes a `token_sequence`, a `token` or the
  raw `info`); the paper's spelling `std::constexpr_print_str(display_string_of(ts))`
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

100007. **Type model.** P4380R1 makes the literal a `std::meta::token_sequence`
   (a range of `std::meta::token`). Here a token sequence is still a
   `std::meta::info`: a reflection of the new kind `REFLECT_TOKENS`. A single
   token (`id`, `str_lit`) is a one-token sequence of type `info`. All existing
   `<meta>` queries on such a value answer as for something that is not a
   type, variable, function, and so on.
100008. **No `+` / `+=`.** `info` is not a class type, so the operators cannot be
   written in the library, and they were not added to the core language.
   Concatenation is `__builtin_token_concat (a, b)` or `^^{ \(a) \(b) }`.
100009. **`$e` / `${e}`** are not implemented.
100010. **`std::meta::id` and `str_lit` return `info`**, not `token`.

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
  - a class type implicitly convertible to `std::meta::info` (and not to
    `token_sequence`): converted, then as `info` (section "Interpolation
    of classes convertible to info").
  - anything else (pointers, `nullptr`, other classes): error.
- From the value, for `info`:
  - a token sequence: **its tokens are inserted in place**;
  - any other reflection, the null reflection included: **one token holding
    the reflection**.

Open points in the paper, and what was chosen:

- *What is a value token?* *(Superseded 2026-12-04: see "Interpolation takes no plain values; interpolated reflections parse as a splice".)* P4380R1 says the token means the value and is not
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
| any other type | one `CPP_DECLTYPE` token carrying the type; a `class`/`struct`/`union`/`enum` (not after `using`) or a `typename` not followed by `::` written before it is dropped |
| a function template | `template [: r :]` |
| a template followed by `< ... > ::` | `template [: r :]` |
| a class or alias template followed by `<` | `typename [: r :]` |
| another template followed by `<` | `template [: r :]` |
| anything else: variable, function, member, enumerator, namespace, base class, value, ... | `[: r :]` |

Exception: after a `typename` written in the sequence no keyword is added.
(Until 2026-12-04 `[: \(r) :]` was left as it is, `^^ \(r)` became `r`,
the class being defined became its injected-class-name and a class-key
before a type was dropped; all removed, see "Interpolation takes no plain
values; interpolated reflections parse as a splice".)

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

100011. **What is a macro (user, 2026-12-01).** Anything that ordinary overload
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
100012. **The result** is converted to `std::meta::token_sequence` as by
   `return` (so a macro may return `list_builder`).
100013. **No ADL**: both arguments are `std::meta` types, ADL would only ever
   add `std::meta`. Lookup is the ordinary unqualified or qualified lookup
   of the name; a block-scope declaration hides as usual.
100014. **Brackets in the argument.** `()`, `[]`, `{}` must all balance, of any
   kind, not only the kind that opened the argument ("mismatched ')' in
   macro argument"). `<>` never count. The preprocessor has run: `#define
   COMMA ,` gives a real comma, and a `)` from a preprocessor macro is a
   real `)`.
100015. **`name !(x)` and `name != x`.** `name !(x)`, with any whitespace, is a
   macro call when `-fproc-macro` is on (tokens, not spelling). `name != x`
   is one `!=` token and never a call; `name!=(0)` compares.
100016. **Expression position: one expression, as if parenthesised.** The
   expansion is parsed with `cp_parser_expression` to its end and is a
   primary-expression: `id!(1 + 2) * 3` is 9. The drafts assumed C-macro
   behaviour (7); changed in the tests. Consequences: a top-level comma in
   the expansion is the comma operator, not an argument separator;
   `decltype(id!(x))` is `int&` (the parenthesised meaning); an expansion
   that is not one complete expression is an error; an empty expansion is
   "the expansion of macro 'm' is empty where an expression is expected".
100017. **Statement position vs expression statement.** A macro call at the
   start of a statement is a statement macro (expansion parsed as
   statements) unless the token after its closing bracket continues an
   expression (`. -> .* ->* ( [ = op= ? , << >> / % ^ | || < > <= >= ==
   != <=>`); then the statement is an ordinary expression-statement that
   starts with an expression-position call. `+ - * &` after the bracket do
   not count (they start the next statement just as well); write
   `(m!(a)) + 1;` for those.
100018. **The `;` after a call** in statement or declaration position belongs
   to the expansion: appended when the expansion does not end in `;`,
   dropped when it does. So `m!(x);` is one statement under `if`/`else`
   either way, and `assert_eq!(a, b);` works with a `do { } while (false)`
   expansion. No `;` after the call is fine when the expansion is complete.
100019. **Declaration position** expansions are zero or more complete
   declarations (member-declarations in a class); what they declare is
   visible afterwards (not hygienic; the same for statements: the
   expansion's locals live in the enclosing block).
100020. **Templates**: expansion happens when the template is parsed; the
    macro sees tokens, never dependent expressions. `fwd!(u)` in a member
    template works.
100021. **Calls that take a token sequence are not memoized** by the constexpr
    call cache (`cxx_eval_call_expression`, `token_args`). Two sequences
    with equal tokens compare equal, so `__tokens_literal` and every
    macro were returning the tokens of the first call with those tokens:
    wrong locations in diagnostics, wrong `source_text_of`.
100022. **`immediate_injection`** takes effect before it returns; later code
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
  is `display_string_of(ts)`. A piece from `split_commas` or `subseq` has its own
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

100023. **The receiver is what the postfix-expression parser consumed** before
   the operator: `a + b.f!()` gives `b`, `-a.f!()` gives `a`, `(a).f!()`
   gives `(a)`, `S{}.f!()` gives `S{}`, `W<int>{3}.f!()` gives the six
   tokens as written (not a template-id token).
100024. **A macro call inside the receiver** (`a.self!().n!()`) is expanded by
   the compiler's own parse of the receiver, but the outer macro gets the
   tokens as written (`a . self ! ( )`), which are expanded again when its
   expansion is parsed.
100025. **The receiver is parsed once by the compiler and discarded.** Errors in
   it are reported even if the macro never uses it; a lambda or a template
   instantiation in it happens once there and once per paste. Nothing is
   evaluated by that parse.
100026. **`.` vs `->` is spelling only.** `s->f!()` with a non-pointer `s` and
   `p.f!()` with a pointer are accepted; the operator is never applied.
   `.*` and `->*` are not receiver forms.
100027. **Only `. identifier !`.** `x.ns::m!()`, `x.template m!()`, `x.~S!()`
   are ordinary member access followed by `!` (errors of that parse).
   `3.twice!()` is a pp-number problem as in ordinary C++; `(3).twice!()`.
100028. **No implicit `*this`.** `debug!(x)` in a member function has an empty
   receiver. A `static consteval` member with the macro signature is found
   where unqualified lookup finds it (inside the class) and nowhere else.
100029. **Statement position follows M4**: the `;` belongs to the expansion;
   `x.m!() + 1;` is a statement macro followed by `+ 1;`. When several
   calls stand outside brackets in one statement, the statement macro is
   the first one whose closing bracket is not followed by a continuing
   token (`a.get!().v.add!(1);` : `add`, receiver `a.get!().v`).
100030. **Class scope**: no receiver form in member-declaration position.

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

**Superseded declaration form (2026-12-04).** The annotation
`[[=std::meta::macro_expr(^^impl)]]` and `std::meta::macro_expr` are
removed; expression and operator macros are declared
`consteval name!(params) = impl;` / `consteval operator@(params) = impl;`
(R6 and "Operator macro declarations; the annotation removed
2026-12-04" at the end of this file). The text below describes the
original M8 representation; selection and expansion are unchanged.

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
  `cp_bind_template_parms` (was `cp_bind_template_parms`).
- `cp-tree.def`: `MACRO_EXPR_CALL` (table index, object, arguments);
  `pt.cc` `tsubst_expr` handles it and arms the operator slot.

### Decisions (all open; the user has not confirmed any)

100031. **Which kind of macro is `name!(...)`: decided by name lookup alone.**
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
100032. **`obj.f!(...)` can resolve to a non-member annotated function that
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
100033. **The selected function decides, not the name**: if overload
   resolution picks an unannotated function, the call is an error
   ("selects X, which is not an expression macro"). Mixed overload sets
   are allowed.
100034. **The impl is not checked at the declaration**; a wrong impl
   (not a function, wrong signature) is diagnosed at the first call.
100035. **Arguments are parsed once to select and their tokens are parsed
   again inside the expansion.** Outside templates the selection parse is
   an unevaluated operand. Inside templates it is evaluated, so that a
   lambda captures what a type-dependent call's arguments name. Side
   effects of the first parse on the compiler (lambda closure types,
   instantiations) remain. *Superseded 2026-12-01 (round b, parse
   cache): the selection parse is always evaluated and its result is
   used where the expansion has the argument's tokens whole.*
100036. **Annotation of the selected specialization.** For a function
   template, the annotation is read from the specialization overload
   resolution selected, i.e. with deduced and explicit template arguments
   substituted: `[[=macro_expr(^^cast_impl<T>)]]` evaluates
   `cast_impl<long>` for `cast_to<long>!(x)`. Nothing was needed for
   this beyond reading `DECL_ATTRIBUTES` of the specialization: the
   reflection branch already substitutes annotations.
100037. **Template-ids.** `cp_macro_name_bang` recognises
   `name < ... > ! bracket` by counting brackets (`<`/`>` only outside
   `()[]{}`; `>>` closes two). The template arguments are parsed with
   `cp_parser_enclosed_template_argument_list`; if an earlier tentative
   parse already made a `CPP_TEMPLATE_ID` token, its arguments are used.
   Raw-token macros keep the simple-identifier rule.
100038. **`[: r :]` as a template argument for a template template
   parameter** (P2996 splice-template-argument) was missing in the base
   for function templates (`std::ranges::to<[:^^std::list:]>(v)` failed);
   added at the top of `cp_parser_template_argument` for non-dependent
   splices of class templates, alias templates and template template
   parameters. This is what `\(^^C)` in `std::ranges::to<\(^^C)>(...)`
   becomes.
100039. **Type-dependent calls** (object, an argument, an explicit template
   argument or the name is dependent): a `MACRO_EXPR_CALL` node keeps the
   object and the arguments (for substitution and selection) and an index
   into `late_macro_table` (name, lookup result, receiver and argument
   tokens, `current_template_parms`, explicit template arguments). At
   instantiation the arguments are substituted (unevaluated), the
   declaration is selected, the impl evaluated and the expansion parsed by
   a fresh parser (spike branch `spike-late-parse`): the template
   parameter names of the enclosing templates are bound to the
   instantiation's arguments in a block scope
   (`cp_bind_template_parms`), local variables are found because the
   instantiated function body is the current scope, and capture proxies
   are accepted by lookup while `late_parse_depth` is set. A non-dependent
   call inside a template is expanded when the template is parsed.
100040. **Operator form.** The annotation on an `operator` declaration; the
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
100041. **Operator form in templates.** For a type-dependent operator
    expression the parser records where the operands' tokens are (four
    token pointers per expression, in a side table keyed by the
    expression node; no token copy) and `tsubst_expr` arms the slot for
    such nodes; selection and expansion happen at instantiation with the
    same late parse as 9. Partially instantiated copies of the node
    inherit the entry.
100042. **Errors are reported by the macro throwing**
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
  `injection_parser_frames`, `cp_bind_template_parms`,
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
100043. **Positions.** Member-declaration and namespace-scope declaration: the
   tokens are parsed as member-declarations / declarations. Start of a
   statement: statements, unless the token after the `!` continues an
   expression by M7's list (`cp_token_continues_expression_p`: `.` `->`
   `(` `[` assignment operators `,` `?` `<<` `>>` `/` `%` `^` `|` `||`
   comparisons; NOT `*` `+` `-` `&` `&&`, which can start an operand), in
   which case the statement is an expression statement. A `;` after
   `name!` in these positions belongs to the expansion (M4 rule), so both
   `getter!` and `getter!;` work.
100044. **In an expression the tokens are ONE expression**, parsed on their
   own (`cp_parser_expression`) and used as the primary-expression that
   the following tokens continue. So `callee!(1)` with
   `callee = ^^{ f }` is `f(1)`, `arr![1]` subscripts, `obj!.m` is member
   access (the main session's default for `name!(...)`), and
   `two! * 3` with `two = ^^{ 1 + 1 }` is `(1 + 1) * 3`. It is not token
   pasting: `1 op!` with `op = ^^{ + 1 }` is an error, and so is a
   sequence that is not a complete expression. The call `f(1)` is made
   without argument-dependent lookup (the name was resolved inside the
   expansion).
100045. **`name != x`** is the comparison: the lexer makes `!=` one token.
   `name! = x` (with a space) is an assignment to the expansion.
100046. **Which variables.** Any variable of that type whose value is a
   constant expression: namespace scope, local `constexpr`, static data
   members (also as `C::name!`). Not variable template specializations
   (`name<int>!`), not data members through an object, not function
   calls (`f()!`).
100047. **Templates.** A sequence whose value does not depend on a template
   parameter expands when the template is parsed. If the variable's type
   or value is dependent: error "'name!': the value of 'name' depends on
   a template parameter; expanding a token sequence variable at
   instantiation is not implemented".
100048. **Empty sequence**: fine in statement and declaration positions, an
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
  token sequences: size, indexing, `subseq`, `split_commas`, `display_string_of`,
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
    display_string_of, N tokens                  0.3 / 1.1 / 5.5              0.3 / 1.1 / 4.6    about linear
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
  lexer per expansion is O(1); display_string_of is one pass.

## Round 2026-12-02: `!` matches macros only; dependent receivers wait for instantiation

User decisions of 2026-12-02. They replace "member first" of 2026-12-01
and the rule that a visible raw-token macro is expanded at the template
definition. Tests: `receiver-macros-only.C` (run),
`receiver-macros-only-neg.C`.

### 1. The rule for `obj.name!(...)` / `obj->name!(...)`

`!` only ever matches macros. Ordinary member functions and data members
named `name` take no part, as if they were not there.

100049. The class of `obj` and its bases: the members named `name` that are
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
100050. Otherwise the enclosing scopes, as before: a raw-token macro found by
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
| template parameter packs, function parameter packs by name | not visible (KNOWN_ISSUES 111) |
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
instantiation (no cache: KNOWN_ISSUES 120).

- **Loop and switch context.** `cp_parser_consteval_block` records
  `parser->in_statement` and `in_switch_statement_p` of a block-scope
  consteval block in `cp_statement_context` (was
  `cp_consteval_block_in_statement`);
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

## X5: splicing constructors and destructors

Written on branch `x5-splice-ctor-dtor` on top of the merged tip
(`d4c4835dc4a`). Independent of token injection: P2996 makes a
splice-expression that designates a constructor or destructor ill-formed
([expr.prim.splice]/2) and leaves the feature to a later paper. There is no
paper text to follow, so everything below is a decision of this
implementation.

Flag: `-fsplice-ctor-dtor`. It implies `-freflection` (so it needs
`-std=c++26`). No feature-test macro. Without the flag nothing changes: the
old diagnostic ("cannot use constructor or destructor ... in a splice
expression") is issued from the same place with the same text.

### What exists

| Construct | Status |
|---|---|
| `[:ctor:](args)` | prvalue of the constructor's class, direct-initialized by a call to exactly that constructor |
| `[:ctor:]{args}` | direct-list-initialization with exactly that constructor (ordered evaluation, no narrowing, `initializer_list` formed for an initializer-list constructor); only when the splice is not dependent |
| `[:ctor_tmpl:](args)`, `template [:ctor_tmpl:]<targs>(args)` | constructor templates, with deduction or explicit template arguments |
| `obj.[:dtor:]()`, `ptr->[:dtor:]()` | explicit destructor call, type `void` |
| `new [:ctor:](args)`, `new [:ctor:]{args}`, `new [:ctor0:][n]`, placement and `::new` forms | since 2026-12-02, see "new with a constructor splice" |
| dependent `[:R:](args)`, `template [:R:]<targs>(args)`, `p->[:R:]()` | checked at instantiation; work when `R` turns out to be a constructor or destructor |

```c++
struct S { S(int, int = 7); explicit S(double); S(const S&) = delete; ~S(); };
constexpr auto c = /* reflection of S(int, int), e.g. from members_of */;
S a = [:c:](1, 2);          // guaranteed elision: no copy
auto b = [:c:](1);          // default argument
int n = [:c:](2.5).x;       // temporary; 2.5 is converted to int
p->[:^^S::~S:]();           // same as p->~S()
```

### Decisions

100051. **The call is the unit.** A constructor or destructor splice is valid
   only when the next token after the splice (after its template argument
   list, if any) starts the argument list. `[:ctor:]`, `&[:ctor:]`,
   `([:ctor:])(1)`, `(p->[:dtor:])()` and `obj.[:dtor:]` are errors. For a
   dependent splice the parser records what it saw in `SPLICE_EXPR_CALL_P`
   (`TREE_LANG_FLAG_5` of `SPLICE_EXPR`, new) and `tsubst_splice_expr`
   passes it on; `check_splice_expr` got a trailing parameter
   `call_p = false`, so every other caller (`constant_of` in reflect.cc)
   keeps rejecting constructors and destructors.
100052. **No overload resolution among the constructors of the class**, in the
   sense that the candidate set is that one constructor. The ordinary call
   machinery (`build_new_method_call`) is still what builds the call, so
   implicit conversions of the arguments, default arguments, an ellipsis,
   template argument deduction, deleted functions, `consteval` and
   `noexcept` behave as for any call. A mismatch reads "no matching function
   for call to 'S::S(int, int)'" with the one candidate, or is a conversion
   error. SFINAE-friendly (works in a requires-expression).
100053. **Direct-initialization**: `explicit` constructors are fine in every
   context, also `S x = [:explicit_ctor:](1);` and `return [:c:](1);`.
100054. **A prvalue like `T(args)`.** The result is what `build_cplus_new` makes
   of a call on a dummy object (`TARGET_EXPR` of an `AGGR_INIT_EXPR`), the
   same tree a functional cast produces. Elision in initializers, return
   statements, `new T([:c:](...))`, placement new, default member
   initializers and constant evaluation come from that; nothing is special
   in those places.
100055. **Access is not checked for constructors** (`dk_no_check` around the
   call), like other splices.
100056. **`[:default_ctor:]()` value-initializes when the default constructor is
   not user-provided** (implicit or defaulted on first declaration), like
   `T()`. Calling a trivial constructor would leave the members
   indeterminate; `build_value_init` zero-initializes first. With a
   user-provided default constructor it is a plain call.
100057. **Abstract class**: error "cannot construct an object of abstract type".
100058. **Braces are direct-list-initialization with the spliced constructor**
   (user correction; the first version treated `{a, b}` as `(a, b)`).
   `[:ctor:]{a, b}` keeps every rule of `T{a, b}` except the choice of the
   constructor: the elements are evaluated strictly left to right, a
   narrowing conversion is ill-formed (same diagnostic as `T{2.5}`: an
   error for a constant, the `-Wnarrowing` warning for a non-constant, as
   GCC does everywhere), and when the spliced constructor is an
   initializer-list constructor the elements form the `initializer_list`
   (`[:il_ctor:]{1, 2, 3}`); for any other constructor the elements are
   the arguments, even if the class has an initializer-list constructor
   that `T{...}` would have preferred. A designated list is an error.
   Mechanism: the parser passes the list as the single argument with
   `CONSTRUCTOR_IS_DIRECT_INIT` set, exactly what `T{...}` hands to
   `build_special_member_call`; `build_new_method_call` then runs
   `add_list_candidates` on the one-candidate set, which gives the two
   phases, `LOOKUP_NO_NARROWING`, and `LOOKUP_LIST_INIT_CTOR` (from which
   `build_over_call` sets `CALL_EXPR_ORDERED_ARGS`). Two cases where that
   code would not call the spliced constructor are unpacked into plain
   arguments in `build_spliced_ctor_call` first: an empty list (it would
   value-initialize whatever the constructor is; now `[:default_ctor:]{}`
   is `[:default_ctor:]()`, decision 6, and `{}` with any other constructor
   is a call with no arguments) and an aggregate class (it would do
   aggregate initialization; only the implicit default/copy/move
   constructors exist there). `[:il_ctor:]{}` therefore passes no
   arguments, where `T{}` would not pick that constructor at all.
   The braced list is parsed inside `cp_parser_splice_expression`, only
   when the splice is already known to designate a constructor: after a
   dependent splice `{` cannot be taken, because `requires [:R:] { ... }`
   (a requires-clause followed by a function body) has the same shape.
   Dependent elements after a non-dependent splice are fine.
100059. **Constructor templates** work with deduction and with explicit
   arguments; a reflection of a specialization from `substitute` also
   works. The template-id is not resolved to a specialization up front
   (`resolve_nondeduced_context` is skipped for a constructor), because the
   reflection holds the maybe-in-charge template and the call must go to its
   complete-object variant.
100060. **Destructor: what `obj.~T()` does.** `finish_class_member_access_expr`
    replaces the destructor from the reflection by its complete-object
    variant; from there it is an ordinary member function splice. Trivial
    destructors become the usual no-op that ends the lifetime; in constant
    evaluation the lifetime ends as with `x.~T()`.
100061. **A virtual destructor is called virtually**, as `p->~B()` is and as
    `p->[:^^B::f:]()` is for a virtual member function in this
    implementation (a splice is not a qualified name, so
    `BASELINK_QUALIFIED_P` is not set). `b_ptr->[:^^B::~B:]()` on a `D`
    object runs `~D` then `~B`; so does `d_ptr->[:^^B::~B:]()`.
100062. **A base class destructor on a derived object** is accepted
    (`d.[:^^B::~B:]()`, as `d.B::~B()`): with a non-virtual destructor it
    destroys the base subobject only.
100063. **Wrong class** is the existing member-splice diagnostic: "'S::~S()' is
    not a member of 'O'". A non-class object: "request for member ... which
    is of non-class type". There is no pseudo-destructor form, since no
    reflection designates the destructor of a scalar type.
14. **`new`**: `new T([:c:](...))` and `new (p) T([:c:](...))` construct
    in place through elision. Since 2026-12-02 the splice can also be the
    new-type-id itself, see "new with a constructor splice" below.

### new with a constructor splice (user decision 2026-12-02)

| Construct | Status |
|---|---|
| `new [:ctor:](args)`, `new [:ctor:]{args}` | allocates the constructor's class, initializes with exactly that constructor |
| `new (place) [:ctor:](args)` / `{args}`, `::new ...` | placement forms and global allocation functions |
| `new [:ctor_tmpl:]<targs>(args)` | constructor template with template arguments |
| dependent `new [:R:](args)` / `{args}` | checked at instantiation |
| `new [:ctor:][n]`, `new (place) [:ctor:][n]`, `::new` | array of the class, every element initialized by the spliced constructor with no arguments (user change of 2026-12-02; it was an error first) |
| `new [:ctor:][n]` with parameters, also all defaulted | error "a constructor splice in an array new-expression must name a constructor without parameters" |
| `new [:ctor:][n](...)` / `{...}` | error "... cannot have an initializer" |
| `new [:ctor_tmpl:](args)` | error "... needs template arguments" |

- **Meaning: `new [:c:](args)` is `new C([:c:](args))`**, where `C` is the
  class of the constructor, and `new [:c:]{args}` is `new C([:c:]{args})`.
  The initializer is the prvalue of the expression form (decisions 2 to 8:
  one candidate, explicit is fine, list semantics with left-to-right
  evaluation and narrowing checks, value-initialization for a
  non-user-provided default constructor), and guaranteed elision makes it
  initialize the allocated object in place (a deleted copy constructor is
  fine). `build_new` sees an ordinary `new C(prvalue)`: the allocation
  function is looked up for `C` (class-specific `operator new`, placement
  arguments, `align_val_t` for an over-aligned class), the matching
  deallocation function is used if the constructor throws, and `delete`
  is unchanged. Constant evaluation (constexpr `new`/`delete`, C++26
  constexpr placement new into `std::allocator` storage) needs nothing
  more.
- **Constructor templates need template arguments** here (user decision),
  `new [:t:]<char>(65, 9)`; `template` is not written (the new-type-id is a
  type-only context, so `<` after the splice starts a template argument
  list). The expression form `[:t:](args)` still deduces.
- **Parser** (`cp_parser_new_expression`): with the flag, after the
  optional placement, a `[:` starts a tentative parse of
  `[: constant-expression :]`; it is kept only if the splice designates a
  constructor (`spliced_ctor_p`), otherwise the tokens are reparsed as the
  new-type-id, so `new [:^^T:](...)` and dependent splices behave as before.
  The splice-specifier is parsed by hand there rather than by
  `cp_parser_splice_specifier`: that function parses a following template
  argument list with `cp_parser_template_id`, which replaces the tokens by
  a `CPP_TEMPLATE_ID` that the reparse of `new [:^^tmpl:]<int>()` as a type
  would not understand. Template arguments are parsed after the decision,
  then an optional array declarator (`[n]`, also several bounds: only the
  first is the run-time one, as for `new T[n][2]`; not tested).
- **`build_new_spliced_ctor`** (`init.cc`, next to `build_new`): the
  template-argument and array errors, `check_splice_expr` (no initializer
  on a non-array form gives the existing "must be followed by an argument
  list"), then `finish_call_expr` on the constructor (so templates get the
  usual `CALL_EXPR` with the constructor as callee, rebuilt at
  instantiation) and `build_new` of the class with that one initializer.
- **Array form `new [:c:][n]`** (user change 2026-12-02): `c` must have no
  parameters at all (`FUNCTION_FIRST_USER_PARMTYPE` is `void_list_node`); a
  constructor whose parameters all have defaults is rejected. No
  initializer. `n` may be a run-time value. Every element is initialized by
  `[:c:]()`, so there is no overload resolution among default
  constructors (`S(); S(int = 0);` makes `new S[n]` ambiguous, `new
  [:c:][n]` is fine), and an implicit or defaulted default constructor
  value-initializes each element (decision 6), where `new S[n]` would leave
  a trivial `S` uninitialized. Mechanism: `build_new` of `new C[n]()` (the
  value-initialization form, so that `build_new_1` calls `build_vec_init`
  and its per-element loop runs even for a trivial class) while the file
  static `spliced_array_ctor` / `spliced_array_type` are set
  (`make_temp_override`); in the loop, an element of that type is
  initialized by `cp_build_init_expr (elt, build_spliced_ctor_call (c,
  {}))` instead of `build_value_init`. Everything else is `build_new_1` as
  usual: `operator new[]` of the class or the global one, the array cookie
  (none for the reserved placement form), the cleanup that destroys the
  constructed elements when one constructor throws, `delete[]` unchanged.
  In a template (non-dependent splice, any `n`), the `NEW_EXPR` is built
  raw with the constructor in its initializer operand and
  `NEW_EXPR_SPLICED_CTOR_P` (`TREE_LANG_FLAG_1`, new) set; the
  `NEW_EXPR` case of `tsubst_expr` takes it from there and calls
  `build_new_spliced_ctor` again. A dependent splice reaches the same
  function through the `SPLICE_SCOPE` path below with the bound as
  `nelts`.
- **Dependent splice**: `new [:R:](args)` parses `[:R:]` as a dependent
  type (`SPLICE_SCOPE`), as before. The `NEW_EXPR` case of `tsubst_expr`
  (`pt.cc`) substitutes the splice expression first when the type is a
  type `SPLICE_SCOPE`; if it designates a constructor it calls
  `build_new_spliced_ctor` with the substituted initializer, which already
  has the right shape (an expression list, or one direct-init list for
  braces). Unlike the expression form (KNOWN_ISSUES 121), braces work after
  a dependent splice here: after `new` there is no `requires` ambiguity.
- Tests: `new1.C` (every form at run time, with a trace of which
  constructor and which allocation function ran, overload resolution and
  `T{...}` would pick others), `new2.C` (constant evaluation, also
  `new[]`/`delete[]`), `new3.C` (templates), `new4.C` (array form at run
  time: per-element trace, placement into a buffer, class `operator new[]`,
  value-initialization, templates), `new-error1.C`.

### Where things happen

- `gcc/c-family/c.opt`, `c-opts.cc`: the flag; it sets `flag_reflection`.
- `reflect.cc`: `check_splice_expr` (the gate and the new diagnostics),
  `spliced_ctor_p`, `complete_cdtor_clone`, `build_spliced_ctor_call`.
- `parser.cc`, `cp_parser_splice_expression`: computes `call_p`, leaves a
  constructor as the callee for the postfix-expression loop, parses the
  braced form.
- `semantics.cc`, `finish_call_expr`: a callee that is a spliced
  constructor goes to `build_spliced_ctor_call`. This is the one place that
  serves the parser, non-dependent calls in templates (the `CALL_EXPR` keeps
  the constructor as its function and is rebuilt at instantiation) and
  dependent splices (`tsubst_splice_expr` returns the constructor, the
  `CALL_EXPR` case calls `finish_call_expr`).
- `typeck.cc`, `finish_class_member_access_expr`: destructor to its
  complete-object variant, also when `splice` wrapped it in a `BASELINK`.
- `pt.cc`, `tsubst_splice_expr`: carries `SPLICE_EXPR_CALL_P`.

Tests: `gcc/testsuite/g++.dg/splice-ctor-dtor/` (`ctor1.C` forms and
elision, `ctor2.C` constant expressions and special cases, `ctor3.C`
templates, `brace1.C` and `brace2.C` the braced form and its errors,
`dtor1.C`, `dtor2.C` constant evaluation, `template1.C` dependent splices,
`error1.C`, `noflag1.C`).

## M10: declaration cloning (P4380R1 §2.7 to §2.9)

Flag: `-ftoken-injection`. The paper gives the API (§4.1) and three
examples and no wording; everything below that is not in the API listing
is a decision of this implementation.

### What exists

| Construct | Status |
|---|---|
| `clone_naming`, `template_list_options`, `argument_list_options` | aggregates in `<meta>`, the paper's members and defaults |
| `declaration_of(info, clone_naming = {})` | a declaration description of a function, a function template or any other template |
| `is_declaration_spec(info)` | true exactly for descriptions |
| `make_override(info)`, `make_noexcept(info)` | a new description with the transformation added |
| `\(d)` | the tokens of the declaration head; the user writes `\(d) { body }` or `\(d);` |
| `template_parameter_list_for(d, {.defaults})` | `class T0, size_t T1, class... T2` |
| `template_argument_list_for(d)` | `T0, T1, T2...` |
| `argument_list_for(d, {.forward})` | `static_cast<decltype(p0)&&>(p0), p1...` or `p0, p1...` |
| `forwarding_call_for(d, receiver, {.forward})` | the call of the source with the clone's parameters |

Exit examples, all compiled and run by `check-g++`:
`clone-exit-logging-vector.C` (the non-template `LoggingVectorInt` clones
the 48 named member functions and member function templates of the real
`std::vector<int>` and forwards each with `forwarding_call_for`; the
paper's `main` unchanged), `clone-exit-mocking.C` (`MockCalculator`, the
paper's §2.8 with `make_override`, `make_noexcept`, `argument_list_for`,
default arguments), `clone-bindings-head.C` (§2.9: partial specializations
of `std::tuple_size` / `std::tuple_element` injected into `std` from
`template_parameter_list_for` / `template_argument_list_for` of a class
template). The first two are not class templates and the third has no
annotation hooks because M6 and M9 are not in this tree.

One real output, for `std::vector<int>::insert(const_iterator, It, It)`
(`display_string_of`; `^^X` is an entity token):

    \(d):  template<class T0,class T1=^^std::_RequireInputIter<T0 > >constexpr
           ^^std::vector<int>::iterator insert(^^std::vector<int>::const_iterator p0,T0 p1,T0 p2)
    call:  ( impl).template insert<T0,T1 >(static_cast<decltype(p0)&& >(p0),
           static_cast<decltype(p1)&& >(p1),static_cast<decltype(p2)&& >(p2))

### Representation

- A description is a `REFLECT_EXPR` of the new kind `REFLECT_DECL_SPEC`
  (`cp-tree.h`). Its handle is a `TREE_VEC` of five: the `FUNCTION_DECL` or
  `TEMPLATE_DECL` (`DECL_SPEC_DECL`), the replacement name as a `TOKEN_SEQ`
  or null (`DECL_SPEC_NAME`), the two prefixes as identifiers
  (`DECL_SPEC_TPREFIX`, `DECL_SPEC_PPREFIX`) and the transformations as an
  `INTEGER_CST` (`DECL_SPEC_FLAGS`: 1 override, 2 noexcept).
- **Nothing is cloned when the description is made.** Every fragment is
  built from the source's trees when it is asked for, by `struct
  decl_cloner` in `parser.cc` (it needs `cp_token`). The description is a
  value: `make_override` copies the vector and sets a bit.
- The kind was added next to `REFLECT_TOKENS` everywhere that one is
  special: `compare_reflections` (`decl_specs_equal_p`),
  `display_string_of` and `%E` (`<declaration description of f(int)>`),
  mangling (`sorry`), visibility (TU-local), `cp_walk_subtrees` (opaque),
  the template argument hash, `tsubst_expr` (returned unchanged),
  `value_dependent_expression_p` (never dependent).
- No new builtin function: three new operations of `__builtin_token_seq`
  (7 `declaration_of`, 8 the transformations, 9 the four fragments) and
  one of `__builtin_token_query` (4 `is_declaration_spec`).
  `\(d)` needs nothing in `<meta>`: `__interp` already sends every `info`
  to `__builtin_token_seq(1, r)`, which now returns the head when `r` is a
  description instead of one entity token.
- `for_each_template_parm` (`pt.cc`) is no longer `static`.

### What the head is made of

In this order: `template < parameters >`, `requires ( C )` for the
template-head constraints, `static`, `consteval` or `constexpr`,
`explicit`, the return type (not for constructors and conversion
functions), the name, `( parameters )`, cv-qualifiers, ref-qualifier,
`noexcept` (only after `make_noexcept`), `override` (only after
`make_override`), `requires ( C )` for a trailing requires-clause of a
template. No body, no `;`.

- **Types.** A type that does not depend on a template parameter is one
  entity token (the M3 `CPP_PREPARSED_EXPR` holding the reflection of the
  type), so it means the same wherever the clone lands, private member
  types included. A dependent type is written out with the clone's
  parameter names where its structure is simple: the clone's own template
  parameters, cv-qualifiers, `*`, `&`, `&&`, pack expansions, `typename
  T0::a::b`, `auto` / `decltype(auto)`, `TT<args>` for a template template
  parameter, specializations of namespace-scope class templates and alias
  template specializations (entity token of the template, then the
  arguments). Every other dependent type (arrays and functions of
  dependent types, `decltype(expr)`, members of dependent class template
  specializations by `TEMPLATE_ID`, templates nested in dependent classes)
  is one entity token holding the dependent type itself.
- **Expressions** (default arguments, default template arguments that are
  not types, constraint-expressions, constant template arguments inside a
  dependent type) have no token form, the tokens are gone after parsing.
  A reference to a constant template parameter of the clone is its name;
  an empty or simple braced-init-list is written with braces; everything
  else is one `CPP_PREPARSED_EXPR` token holding the expression tree
  (the parser reads it as a finished primary-expression).
- **What a dependent tree in a token means.** GCC identifies a template
  parameter by level and index, not by declaration, so a dependent type or
  expression of the source means the clone's parameters *when the clone's
  template parameter list is at the same depth as the source's*: a
  namespace-scope function template cloned at namespace scope or into a
  non-template class, a member template of a class template
  *specialization* (levels are reduced by the partial instantiation)
  cloned into a non-template class. This is what makes dependent default
  arguments, `decltype(t + u)` return types (which even name the source's
  parameters) and constraints work today (`clone-dependent.C`). Cloned
  into a class template (M6, `sorry` today) the levels would be off by
  one; that case needs a `tsubst` of those trees with a level shift, or
  token ranges kept at parse time.
- **Members of a class template specialization.** Default arguments are
  instantiated on demand in GCC: the head calls `tsubst_default_argument`
  for a non-template member, and substitutes the enclosing arguments
  (`processing_template_decl` raised) for a member template. Constraints
  of a member template are kept in terms of the most general template:
  they are substituted the same way (`tsubst_constraint`) and then
  unshared, because atomic constraints are identified by the address of
  their expression and sharing the source's expression tripped an
  assertion in `parameter_mapping_equivalent_p`.
- **Parameter names**: `p0`, `p1`, ... in declaration order; an explicit
  object parameter is `this T p0` and counts. **Template parameter
  names**: `T0`, `T1`, ... for the innermost list, unnamed ones included.
  A constrained parameter (`std::integral I`) becomes `class T0` plus the
  constraint in the `requires` after the template head (GCC folds
  type-constraints into `TEMPLATE_PARMS_CONSTRAINTS`).
- **Name.** `clone_naming::name` if not empty, spliced as it is; else the
  source's identifier, `operator` plus the operator's tokens, or
  `operator` plus the type for a conversion function.

### Decisions (the paper is silent on each)

100064. **Decl-specifiers are part of the head**: `static`, `constexpr` /
   `consteval`, `explicit`. So a clone of a `constexpr` function is
   `constexpr` (all of `std::vector`), and `constexpr \(d)` on such a
   source is the error "duplicate 'constexpr'". `virtual`, `inline`,
   `friend` and attributes are not cloned. Nothing can be written before
   `\(d)` when the source is a template (the head starts with
   `template<...>`). The drafts wrote `constexpr \(d)` everywhere; changed
   there.
100065. **noexcept is stripped**, also `noexcept(expr)`, as §2.8 says;
   `make_noexcept` gives the unconditional form, also on templates. The
   paper calls this an open question.
100066. **Errors, not exceptions.** Every misuse (`declaration_of` of
   something else, `make_override` on a template or a non-member, a
   fragment function on a non-description, a non-terminal pack in
   `template_argument_list_for`) is an error at the user's call and makes
   the evaluation non-constant. The other `<meta>` functions throw
   `std::meta::exception`; these are builtins of the token family, which
   never did.
100067. **What `declaration_of` accepts**: any function except a destructor
   (constructors, operators, conversion functions, static and explicit
   object member functions, free functions), function templates, and any
   other template (class, alias, variable template, concept) for the two
   template lists. `\(d)` of a non-function template is an error; a
   constructor needs `clone_naming::name` (it is then a constructor of the
   class it is injected into if the name is that class).
100068. **Equality** is structural: same source, same name tokens, same
   prefixes, same transformations. `declaration_of(^^f) ==
   declaration_of(^^f)`. A description is not a function, type or
   template for any other query.
100069. **`make_override`** needs an implicit object member function that is
   not a template; whether it overrides anything is checked where the
   clone is injected ("marked 'override', but does not override").
   Applying it twice is the same as once. `final` and `virtual` of the
   source are not carried over.
100070. **`forwarding_call_for` on a member function**:
   `static_cast<cv C ref>(receiver).name(args)` where `C` is the *source's
   class* (an entity token) and `cv`/`ref` the member's qualifiers; no
   cast (`(receiver).name(args)`) when the member has neither. The cast is
   what makes each clone call the overload it was cloned from (`get()` /
   `get() const`, `&` / `&&`). Consequence: the receiver has to be a `C`
   or derived from it; duck typing on another class works only for
   unqualified members.
100071. **The name in the call is the source's**, looked up as a member by
   identifier (so overload resolution runs again among the source class's
   overloads with the clone's parameter types), never
   `clone_naming::name`. Operators are called as `.operator+=(args)`,
   conversion functions as `.operator T()`.
100072. **Explicit template arguments in the call** ("which, if any, must be
   provided explicitly?"): the leading template parameters up to the last
   one that cannot be deduced from the function parameters (computed with
   `for_each_template_parm` on the parameter types, non-deduced contexts
   excluded); a trailing pack and deducible parameters after that point
   are left to deduction; a parameter with a default argument that is not
   deducible is passed (the clone may have been called with another
   argument). `.template name<T0, T1>(...)` is written only when there is
   at least one. Passing all of them was tried first and is wrong with
   `{.forward = false}`: `T0` of `f(T0&&)` pinned to `int` cannot bind the
   lvalue `p0`. A conversion function template gets none.
100073. **Static member functions**: `C::name(args)`, the receiver is not
    used. **Free functions and function templates**: the entity token of
    the function or template (`[: f :](args)`, `template [: t :]<T0>(args)`),
    the receiver is not used. **Explicit object member functions**:
    `(receiver).name(args)` without a cast and without `p0`; the clone's
    body has no `this`, so the receiver is written with `p0`
    (`^^{ p0.impl }`). **Constructors**: an error; use
    `argument_list_for` in a mem-initializer.
100074. **`argument_list_for`** never lists an explicit object parameter. A
    C variadic `...` is cloned in the head and absent from the list (it
    cannot be forwarded).
100075. **Forwarding** is `static_cast<decltype(p)&&>(p)` for every parameter,
    by-value ones included (they are moved), as §4.1 writes it.
100076. **`template_parameter_list_for` on a non-template** is the empty
    sequence, `template_argument_list_for` too. With `{.defaults = false}`
    no default argument is written (needed for partial specializations).
    Constraints of the template are not in the list (they are in `\(d)`).
100077. **`clone_naming::name` is not checked.** Any tokens; what is not a
    declarator-id fails where the clone is injected. `operator()` works.
15. **Where a head may be injected** is not restricted: member function
    into a namespace (`void f(int)`), free function into a class.
    Qualifiers that make no sense there are the ordinary errors.
16. **Locations.** All tokens of a fragment have the location of the
    user's call that made it (the `\(d)` or the `forwarding_call_for(...)`),
    so errors in a head point at the interpolation; the tokens of
    `clone_naming::name` keep theirs.
17. **Trailing requires-clause of a non-template member** (`void f()
    requires C<T>` in a class template) is dropped: the clone would be a
    non-templated function, where a requires-clause is ill-formed.

### Adaptation of the draft tests

13 drafts from `tests-draft/m10`, now `clone-*.C`, plus `clone-more.C`
and `clone-dependent.C` written here. Changed: the two exit examples are
non-template classes (M6); `clone-bindings-head.C` calls the hook from a
`consteval` block and writes the injected member by hand (M9);
`try`/`catch` of `std::meta::exception` became `dg-error` at the call
(decision 3); `constexpr \(d)` (decision 1); "two descriptions are
distinct" became structural equality (decision 5); the explicit object
parameter is `p0` (so `argument_list_for` gives `p1`); the invented
`template_parameters_of` was replaced; a template template argument that
never matched was replaced; `dg-error` lines moved to where the tokens
were made (decision 16). Negative tests prune the "in token sequence
injected here" lines.

## X4 native_call: natively compiled metafunctions

User design of 2026-12-01. A native metafunction is ordinary run-time
code in a shared library that the compiler loads; at the call site it is
a compile-time call. It can do what constant evaluation cannot (read
files, run a shader compiler, call a C library).

    // only a declaration is needed in the translation unit that uses it
    std::string_view make_getters(std::string_view tokens_text);
    struct P { int x, y;
      consteval { std::meta::queue_injection(
        std::meta::native_call(^^make_getters, ^^{ x y })); } };

    g++ -std=c++26 -fnative-macro-lib=./libmacros.so use.cpp

- `consteval token_sequence std::meta::native_call(info fn, token_sequence args)`
  in `<meta>`. Implementation: `__builtin_token_seq (10, fn, seq)`, i.e. one
  more operation of the existing token builtin (no new builtin code, no
  `metafns.gperf` entry: the token functions never were in that table).
  (Operation 7 on the X4 branch; renumbered 10 in the integration merge,
  because M10 uses 7, 8 and 9.)
  `native_call ()` in `gcc/cp/parser.cc` does the work.
- Flags: `-fnative-macro-lib=PATH` (C++/ObjC++, repeatable, kept in
  `native_macro_libs`) and `-fnative-call`. `-fnative-macro-lib=` implies
  `-fnative-call`, which implies `-ftoken-injection`. Without
  `-fnative-call` a call of `native_call` is an error; with it and no
  library the call is an error too ("no native macro library is loaded").
  `-fproc-macro` is not involved.
- Loading: at the first evaluated `native_call`, every library is
  `dlopen`ed (`RTLD_NOW | RTLD_LOCAL | RTLD_DEEPBIND`) and never closed. A
  library that cannot be loaded is an error at that call (not at startup:
  a translation unit that never calls pays nothing). `PATH` goes to
  `dlopen` as written: without a slash it is searched like a system
  library, so write `./libm.so`.
- dlopen availability: build-b is configured with plugins enabled
  (`ENABLE_PLUGIN`, `HAVE_DLFCN_H` in `auto-host.h`), `parser.cc` defines
  `INCLUDE_DLFCN_H`, glibc has `dlopen` in libc. Nothing else was needed.
  A configuration without `<dlfcn.h>` would not compile `parser.cc`.
- Lookup: `dlsym` in the libraries in command-line order; of the plain
  name (`DECL_NAME`) if the function is declared `extern "C"`, otherwise
  of the mangled name (`DECL_ASSEMBLER_NAME`). Not found: error naming the
  function and the symbol. (Round 2026-12-02 c; before, always the
  assembler name.)
- Signature check (round 2026-12-02 c; it was
  `std::string_view(std::string_view)`): one non-member function
  `std::meta::native_result fn(const char*)`; anything else is an error
  ("does not have the signature"). The check is on the declaration the
  user wrote (return type a class named `native_result` whose context is
  `std::meta`; the only parameter `const char*`). The call goes through a
  pointer of type `struct { bool ok; const char *text; } (*)(const char*)`,
  s- Argument text (round 2026-12-02 c): `source_text_of(args)`, as a
  NUL-terminated string. The argument has to be one piece of source text
  (see that round); anything else throws like `source_text_of`. A
  preprocessor macro in the literal (the example's `SHADER_PATH`) is
  expanded: the text is the one after preprocessing.
- Result (round 2026-12-02 c): `{ true, text }`: the text is copied at
  once (the memory stays owned by the library; a `static std::string` per
  function is enough) and lexed like `std::meta::tokenize`
  (`lex_text_into_tokens`): no preprocessing, tokens located at the call,
  unbalanced braces accepted. A null `text` is the empty sequence.
  `{ false, message }`: `native_call` throws `std::meta::exception` with
  that message (a null one gives "the native function reported a
  failure").
t are expanded, tokens are located at the call).
- One evaluation of `native_call` is one call of the function:
  - calls that take a token sequence are not memoized (M4), so two equal
    calls are two calls;
  - `native_call` marks the evaluation `state_dependent`, so a consteval
    wrapper without token arguments (`consteval auto f() { return
    native_call(...); }`) is not memoized either;
  - speculative evaluations do not call. GCC folds an immediate invocation
    several times before the real evaluation (`fold_for_warn` and
    `cp_fully_fold` on a `return` operand, for instance), and inside the
    call of a consteval function `manifestly_const_eval` is already
    `mce_true`, so the builtin cannot tell from its own context.
    `constexpr_global_ctx::outermost_manifestly_p` records whether the
    outermost evaluation is manifestly constant-evaluated;
    `cxx_constexpr_begin_native_call` makes the builtin non-constant
    otherwise. Measured with a counting function: constexpr variable,
    `static_assert`, consteval block, immediate invocation in an ordinary
    function: one call each; a static member of a class template: one per
    instantiation. Before the fix: up to three.
- An exception that leaves the native function is not handled: cc1plus is
  built with `-fno-exceptions`, so `std::terminate` runs and the compiler
  dies with "internal compiler error: Aborted" after the `what()` line.

### CMake

`contrib/token-injection/cmake/NativeMacros.cmake`:
`target_native_macros(<target> <PRIVATE|PUBLIC|INTERFACE> <lib>...)` adds
`-fnative-macro-lib=$<TARGET_FILE:lib>` for each library, a build-order
dependency, and (not for `INTERFACE`) makes the target's objects depend on
a stamp file that is touched when a library is relinked, so users
recompile when a macro changes (checked with Ninja and Makefiles).
`contrib/token-injection/example/`: MODULE library with `embed_file`
(file content as one string literal token) and `make_getters`, and an
executable with a CTest. With the uninstalled compiler of a build tree:

    B=/opt/p3294/build-b; S=$B/x86_64-pc-linux-gnu/libstdc++-v3
    INC="-B$B/gcc/ -nostdinc++ -I$S/include/x86_64-pc-linux-gnu -I$S/include -I<src>/libstdc++-v3/libsupc++"
    LD="-L$S/src/experimental/.libs -L$S/src/.libs -B$S/src/.libs -Wl,-rpath,$S/src/.libs -L$B/x86_64-pc-linux-gnu/libgcc -Wl,-rpath,$B/gcc"
    cmake -G Ninja -S contrib/token-injection/example -B <dir> \
      -DCMAKE_CXX_COMPILER=$B/gcc/xg++ "-DCMAKE_CXX_FLAGS=$INC" \
      "-DCMAKE_EXE_LINKER_FLAGS=$LD" "-DCMAKE_MODULE_LINKER_FLAGS=$LD"
    cmake --build <dir> && ctest --test-dir <dir>

The rpath matters for the macro library too: the compiler process loads
it, and it must find the libstdc++ it was linked against.

### Tests

`g++.dg/token-injection/native-call-*.C` cover the error paths (flag off,
no library, library that cannot be loaded, wrong signature, not a
function). The positive path needs a prebuilt shared library, which dg
does not make; it is covered by the CMake example (CTest) only.

## Integration of M6, X5, M10, X1 and X4 (2026-12-01)

Branch `integration`, cut from the mainline `8f23c33b6f8` (M1-M5, M7, M8,
member first, qualified macro names, token sequence variables); the five
branches were merged in this order with one merge commit each, whose
messages list every conflict and how it was resolved.

### Collisions that were renumbered

| What | Branches | Result |
|---|---|---|
| `__builtin_token_seq` operation 7 | M10 `declaration_of`, X4 `native_call` | M10 keeps 7 (8 and 9 are its other operations); X4's operation is 10 |
| `reflect_kind` values | M10 `REFLECT_DECL_SPEC`, X1 `REFLECT_FUNCTION_BODY`, `REFLECT_CLASS_DEFINITION` | appended in that order after `REFLECT_TOKENS`; 12 kinds in the 8-bit field |
| KNOWN_ISSUES numbers | every branch numbered from its own base | 1-110 mainline, 111-120 M6, 121-126 X5, 127-139 M10, 140-161 X1, 162-176 X4 (174-176 Windows hosts), 177- integration |

No other shared numbering collided: X5's `SPLICE_EXPR_CALL_P` is the only
user of `TREE_LANG_FLAG_5` on `SPLICE_EXPR`; M6's
`STATIC_ASSERT_IN_STATEMENT` / `STATIC_ASSERT_ACCESS_MARKER_P` are used by
no other branch; no branch added a tree code; only X1 changed
`metafns.gperf` (`metafns.h` regenerated, identical to X1's).

### Interactions checked

- **M6 with M4/M7/M8** (`integration-template-macros.C`). Tokens injected
  into a class or function template and parsed at instantiation may use
  raw-token macros, receiver macros and expression macros (call and member
  form); the instantiation-time parser expands them like the main parser
  does, as non-dependent code. A template that has a dependent
  expression-macro call (M8's `late_macro_table` /
  `cp_late_parse_expression` path) and also injects at instantiation
  works; the injected member can call the late-expanded one. Difference
  from code written in the template at the first integration: member
  first applied to the receiver, which is no longer dependent; resolved by
  the mainline round of 2026-12-02 (KNOWN_ISSUES 177).
- **X1 with M6's split of `cp_parser_class_specifier`.** X1 records the
  member-specification range around `cp_parser_member_specification_opt`,
  which stayed in `cp_parser_class_specifier`; only the late passes moved
  into `cp_parser_late_parse_class_members`. Base-clause recording in
  `cp_parser_class_head` was not touched by M6.
- **X1 with injection and macros** (`token-reflections/integration-injection.C`).
  Body, default-argument and member-specification tokens interpolated into
  `queue_injection` at class scope and in a class template (M6); a body
  containing a raw-token macro call is returned as written and the call
  expands again where it is injected. A function made from injected tokens
  has no recorded body (`function_body_of` throws). With `-fproc-macro` the
  X1 snapshot of the main buffer is M7's (`main_pristine_tokens`).
- **M10 `REFLECT_DECL_SPEC` vs X1 `REFLECT_FUNCTION_BODY` /
  `REFLECT_CLASS_DEFINITION`.** Separate kinds, separate printers (`%E`
  and `display_string_of` have one case each). `declaration_of` refuses
  every reflection whose kind is not `REFLECT_UNDEF`, so a body or class
  definition reflection is not taken for its function or class; X1's
  metafunctions refuse a declaration description (its handle is a
  `TREE_VEC`).
- **M10 with M6** (`integration-clone-in-template.C`). `declaration_of` and
  `forwarding_call_for` in a consteval block of a class template (a
  `sorry` on the M10 branch, which predates M6): the clones are parsed per
  specialization and forward to the member. Cloning a *template* into a
  class template is still the level problem the M10 section describes.
- **X4 after the renumbering**: checked by hand (no dg test can build the
  library): a shared library with `std::string_view f(std::string_view)`,
  `native_call(^^f, ^^{ 2 * 21 })` in a consteval block, compiled, linked
  and run with the build-int compiler; `declaration_of` (operation 7) in the
  same file.


### Windows hosts (x86_64-w64-mingw32)

Verified on Windows 11 with the package from `/opt/p3294/win/build-win.sh`
(cc1plus.exe built by the Canadian cross, UCRT).

- Loading: `native_lib_open`/`native_lib_sym` in `parser.cc` have a
  `_WIN32` branch: `LoadLibraryExA` and `GetProcAddress`. The five kernel32
  functions are declared by hand in `parser.cc` instead of including
  `<windows.h>` (its macros would collide with names in the parser). It does
  not depend on `ENABLE_PLUGIN`: the Windows package is configured with
  `--disable-lto`, which disables plugins, and native_call works anyway
  (the Linux branch needs only `<dlfcn.h>`, not plugin support, either).
- Paths: `/` is turned into `\`. A path with a directory part (or a drive)
  is made absolute (`GetFullPathNameA`) and loaded with
  `LOAD_WITH_ALTERED_SEARCH_PATH`, so DLLs it depends on are searched in
  its own directory first; a bare name (`macros.dll`) uses the normal DLL
  search (which includes the current directory). `C:\x\m.dll`, `C:/x/m.dll`,
  `.\m.dll`, `./m.dll` and `m.dll` all work; from Git Bash, MSYS rewrites
  `-fnative-macro-lib=/c/x/m.dll` to `C:/x/m.dll` before g++ sees it. An
  error prints the path and the system message ("error 126: The specified
  module could not be found.").
- Exports: `GetProcAddress` finds the Itanium-mangled name only if the DLL
  exports it. GNU ld exports every global symbol of a DLL when no symbol is
  `__declspec(dllexport)` and no `.def` file is given, so a plain
  `g++ -shared` DLL works with no annotations (checked with `objdump -p`:
  `_Z10embed_fileSt17basic_string_viewIcSt11char_traitsIcEE` and friends
  are in the export table; libstdc++ symbols are filtered out by the
  auto-export exclusions of ld, a few libgcc unwinder symbols leak,
  harmless). If a library marks anything `dllexport`, auto-export is off
  and the native metafunctions must be marked too;
  `-Wl,--export-all-symbols` forces it. CMake's `WINDOWS_EXPORT_ALL_SYMBOLS`
  is not needed with MinGW.
- C++ runtime: there is no `RTLD_DEEPBIND`, and none is needed: the imports
  of a DLL are bound to the DLLs it names, so it never resolves against the
  libstdc++ linked statically into cc1plus.exe. What matters is that its
  own `libstdc++-6.dll` is found when it is loaded (the `bin/` of the
  compiler is not the directory of cc1plus.exe, and another MinGW on PATH
  may come first). Simplest: link the macro DLL with `-static`
  (`g++ -shared -static`): it then imports only kernel32 and the UCRT, and
  carries its own libstdc++, libgcc and winpthread. `target_native_macros`
  adds `-static` to the link of each macro library on `WIN32`.
- ABI: unchanged code. On Win64 a 16-byte struct is passed by reference to
  a caller-made copy (RDX) and returned through a hidden pointer (RCX), not
  in registers; GCC applies that rule to `sv_abi` and to the
  `std::string_view` of libstdc++ alike (both 16-byte trivially copyable
  classes), and cc1plus.exe is compiled by mingw g++ for the same ABI.
  Checked in the disassembly: the function in the DLL reads the argument
  through `(%rdx)` and keeps `%rcx` as the result address; the
  `sv_abi (*)(sv_abi)` call site passes exactly that. cc1plus is C++14, so
  it cannot name `std::string_view` itself. A DLL built by MSVC is not
  supported (MSVC mangling and string_view layout differ).
- Manual use (Windows, compiler not on PATH):

      g++ -std=c++26 -O2 -shared -static -o macros.dll macros.cpp
      g++ -std=c++26 -fnative-macro-lib=C:/work/macros.dll -DDATA_PATH="\"C:/work/data.txt\"" main.cpp

  `contrib/token-injection/example` builds with
  `cmake -G Ninja -DCMAKE_CXX_COMPILER=<pkg>/bin/g++.exe` and its CTest
  passes; touching `macros.cpp` relinks the DLL and recompiles `main.cpp`.
  build-win.sh ships `contrib/token-injection/{cmake,example}` in
  `<pkg>/share/token-injection/`.

### Merge of the mainline rounds 2026-12-01 b and 2026-12-02 (2026-12-02)

`token-injection` at `8fa63766355` merged into `integration`. What the
mainline added for deferred macro calls duplicated M6's machinery for
injection at instantiation; one mechanism is kept for each:

- **Template parameter names**: `late_bind_template_parms` (mainline) and
  `cp_bind_template_parms` (M6) were the same function, both from the
  spike; only `cp_bind_template_parms` remains.
- **Loop and switch context of statements parsed at instantiation**: one
  global, `cp_statement_context` (M6's `cp_consteval_block_in_statement`
  renamed; `in_statement`, plus 256 for `in_switch_statement_p`). M6 still
  records it on the deferred `STATIC_ASSERT` of a consteval block
  (`STATIC_ASSERT_IN_STATEMENT`) and `tsubst_stmt` sets it; a deferred
  statement macro still records it in its `late_macro_entry` and
  `cp_macro_expr_instantiate` sets it (`temp_override`) instead of the
  former `late_in_statement` / `late_in_switch_p`. Only one place reads
  it: mode 1 of the parse below.
- **The parse at instantiation**: `cp_late_parse_cache` (split out of
  `cp_late_parse_expression`, which now only materializes the expansion
  and calls it) makes the parser, binds the parameter names, applies the
  context, parses (mode 0 expression, 1 statements, 2 macro arguments) and
  tears down. M6's `cp_inject_into_function_instantiation` is now a call
  of mode 1 with the parameters of the most general template, so injected
  statements and deferred statement expansions are parsed the same way
  (also `late_parse_depth`, which makes capture proxies visible in
  lambdas). Garbage collection is held off during every such parse
  (`function_depth`, as M6 did); the mainline's deferred parses did not
  do that before. M6's class-instantiation parser and the lazy bodies are
  a different shape (member-specification, late passes) and stay.
- **`break_maybe_infinite_loop`**: both had added the same guard (no loop
  stack during instantiation); one copy, its comment names both users.
- **`injection_parser_frame`**: M6 added three GC-marked fields; the
  mainline and M3 allocated frames with `ggc_alloc`, leaving them
  uninitialized. All four places now use `ggc_cleared_alloc` (a latent bug
  since the first integration merge, in the namespace injection too).
- **Token store** (`TOKEN_SEQ_TOKENS` is now a function): M10's clone name
  and X4's argument text wrote through it and use `TOKEN_SEQ_TOKENS_RAW`
  on the fresh node now, as the mainline does; X1 (`token_refl_build`),
  M10's fragments and X4's result go through `build_token_seq_reflection`.
  None of them keeps a vector across a concatenation.
- **Spacing of a literal that starts with an interpolation**: the
  mainline's append-in-place path for `s = ^^{ \(s) ... }` skipped "the
  inserted tokens are spaced like the interpolator", so `^^{ \(type) x }`
  lost the space before its first token and a later `+=` printed
  `a ,^^int x` (found by two X1 exit tests that compare `display_string_of`
  output). Now it appends only when the first token is already spaced
  like the interpolator and copies otherwise, so the loop still appends
  from its second round (`seq-leading-interp-space.C`).
- **Hash of template arguments**: token sequences by `token_seq_hash`
  (mainline), declaration descriptions (M10) by kind only, as before.
- KNOWN_ISSUES 177 (receiver macros in injected tokens) is resolved by the
  macros-only rule and the deferral: `integration-receiver-injected.C`
  checks that `held.size!()` written in a class template and injected into
  it give the same result (raw-token macro beside an ordinary member;
  annotated member macro), and the statement form in a loop with
  `continue` in injected tokens.

## Round 2026-12-02 b: splicing, rest-of-block deferral, operator form, bracketless calls

User decisions of 2026-12-02 (`recon/milestones-r1.md`, last sections).
Tests: `splice-*.C`, `defer-block-*.C`, `bracketless-*.C`.

### 1. Splicing replaces the "complete unit" rule

The expansion of every kind of macro (raw-token macro, plain and receiver
form; token sequence variable `name!`; expression macro, call form and
operator form) replaces the tokens of the call in the token stream, and
parsing goes on from where the replaced tokens began, like a C macro.
An expansion is no longer one expression, statement or declaration:
`two! * 3` with `two = ^^{ 1 + 1 }` is 4, `return s.plus!() 1;` and
`s.ty!() x = 3;` work, an expansion may leave a `(` open or close one of
the surrounding code. Macro authors parenthesize.

**Jump tokens.** Tokens cannot move inside a lexer buffer, so the splice
is done with a pseudo token type `CPP_SPLICE_JUMP` and two side tables
(`splice_next`, `splice_prev`: token to token). The first token `c0` of
the call becomes a jump to a new injected buffer

    [jump back to before c0] [tokens of the expansion] [jump to c1]

where `c1` is the first token after the call; the tokens of the call
after `c0` are purged. Invariant: `lexer->next_token` never rests on a
jump or a purged token (`cp_token_settle`, `cp_token_after`,
`cp_token_settle_back`). Every walker of the token buffer follows jumps:
consume, peek_nth, previous_token, purge, rollback, set_token_position,
`cp_lexer_new_from_tokens`, the bracket scans. `cp_lexer_purge_range`
neutralizes balanced jumps inside the purged range.
`cp_pristine_tokens (first, last)` gives the tokens as written when both
ends are in one buffer, and the tokens the parser saw (following jumps)
when the range starts or ends inside an expansion.

**A splice is permanent**, also inside a tentative parse: the macro is
evaluated once and the second parse of the same tokens reads the
expansion. The tentative "firewall" of the earlier rounds is gone.

**Where a call is recognized** (`cp_parser_splice_macro`): at the start
of a statement, a declaration, a member-declaration, a
decl-specifier-seq, a type-specifier-seq, a cast-expression, a
unary-expression, a postfix-expression, and after an operand in the
binary-expression loop (`1 op!`). Not elsewhere: `void g(int close!());`
(after a declarator) is not expanded.

**Receiver form.** `expr.name!(...)` is met by the postfix-expression
loop after `expr` has been parsed. The tokens from the first token of
`expr` to the end of the call are replaced, `cp_splice_restart_at` is set
and the postfix-expression returns; `cp_parser_unary_expression` parses a
cast-expression again from there. The parse cache still applies: a
receiver that the expansion pastes whole is one `CPP_PREPARSED_EXPR`
token holding the expression parsed the first time. Consequences:
`2 * s.v.radd!(1)` with `\(r) + \(a)` is `2 * s.v + 1`; the receiver of a
second call in a chain is the expansion of the first
(`a.same!().nrecv!()` sees `a`); a prefix operator is not part of the
receiver (`-x.m!()`: the receiver is `x`).

**Expression macros.** The call is parsed as before to select the
declaration (arguments parsed as expressions and kept for the cache);
then the tokens of the call, receiver included, are replaced and parsing
resumes at their start.

**Statement, declaration and member positions** restart the statement /
declaration / member-declaration. The `;` rule of the earlier rounds is
kept: a `;` right after the call is dropped if the expansion ends with
`;` (`s.set!(7);`).

**Diagnostics.** "in expansion of macro" notes come from the buffer of
the last consumed token (`cp_current_injection_buffer`), else from the
innermost lexer made for an injection; each such lexer saves and restores
the enclosing "last consumed token". The chain of notes is capped: the
innermost six, `[ skipping N macro expansions ]`, the outermost.

**Depth limit.** 256 nested expansions (chain of
`injected_buffer.parent`): "macro expansions nested more than 256 deep
in the expansion of %qE" (`splice-operator-depth.C`).

### 2. Operator form

`a + b` selecting a `macro_expr` operator: the selection is made on the
parse before the expansion and stands. The tokens from the first token of
the left operand (the operator, for a prefix operator) to the last token
of the right operand are replaced, and:

- binary: the left operand of the current stack entry of
  `cp_parser_binary_expression` is parsed again with
  `cp_parser_cast_expression` and the loop continues with the stack as it
  is; no redesign of the binary-expression parser was needed. The right
  operand was parsed at the precedence of the operator, so in
  `w5 - w3 * 4` the operands are `w5` and `w3 * 4`.
- compound assignment: tail call of `cp_parser_assignment_expression`;
- unary: tail call of `cp_parser_cast_expression`;
- subscript and postfix `++`/`--`: as the receiver form.

Whatever the spliced tokens parse into never revisits a decision already
made. Operators produced by an expansion select operator macros again;
an operator macro that expands to itself runs into the depth limit.
Operands pasted whole are single pre-parsed tokens (parse cache), so a
chain `a + b + c + ...` is linear; see the measurement below.

Not spliced: an operator-form call with type-dependent operands. It has
no lexical marker, so it stays a `MACRO_EXPR_CALL` expression and is
parsed as one expression at instantiation, as before.

### 3. Rest-of-block deferral

In a function template (member functions of class templates and lambdas
included), a macro call whose lookup or selection depends on a template
parameter (type-dependent receiver; dependent arguments of an expression
macro) defers the block-level statement it is in and all following
tokens of the innermost enclosing block up to its `}`.

How: `cp_parser_statement_seq_opt` parses each statement through
`cp_parser_statement_or_defer`. When the dependent call is met
(`cp_splice_defer_hit`), diagnostics are buffered and the statement is
parsed to its end anyway; then the statement is undone (the statements
added to `cur_stmt_list` are unlinked, the names it bound are popped), the
pristine tokens from the start of the statement to the `}` are saved in a
`late_macro_entry` with `block_p`, and one `MACRO_EXPR_CALL` statement
stands for the region. `cp_macro_expr_instantiate` parses the tokens as
statements with the ordinary parser, in the scope of the instantiation
(`cp_late_parse_expression` mode 1: template parameters bound, loop and
switch context restored).

Rules of a deferred region:

- Code before the statement of the call is parsed and checked at the
  definition. Nothing in the region is checked at the definition; a
  template that is never instantiated gets no diagnostics for it.
- Names in the region are looked up at instantiation (not two-phase).
  Exception: a raw-token macro found at namespace scope that is declared
  after the call is an error, "macro %qE was not declared at the point of
  definition of the template".
- `typename` and `template` disambiguators are allowed but not needed:
  the region is parsed as non-dependent code.
- Locals declared before the call are visible; declarations made by the
  region are visible to the rest of the region (which is the rest of the
  block).
- The "no return statement" check (constexpr error, -Wreturn-type) is
  made at instantiation: `language_function::block_deferred` switches it
  off for the template itself.
- Non-dependent macro calls in the region are expanded again for each
  instantiation.
- Nested block: the rest of the innermost block only. A call inside a
  larger statement (`if (c) return t.plus!() 1;`): from the start of the
  block-level statement.

Positions that are not in a block of a function template (default member
initializers, default arguments, variable templates, ...) keep the
mechanism of the previous round: the call is one `CPP_PREPARSED_EXPR`
token holding a `MACRO_EXPR_CALL` and its expansion is parsed as one
expression at instantiation.

### 4. Bracketless calls

`name!`, `expr.name!`, `expr->name!` not followed by `(`, `[` or `{` are
the call with empty arguments; lookup and selection are those of
`name!()` / `expr.name!()`. If, with a receiver, no macro is found and
the class of the object has a static data member `name` whose constant
value is a `std::meta::token_sequence`, the tokens of that value replace
`name !` only; the receiver and the `.` stay (`obj.getter!` with
`static constexpr auto getter = ^^{ get() };` is `obj.get()`).
For `ptr->name!` the class searched is the one `->` reaches: a class's
`operator->` is applied repeatedly, as for the built-in `->`, and the
member of the final pointee is used, not one of the smart pointer
(2026-12-04, user decision; the same as the friend-macro lookup of an
`->` receiver and the Clang port; `bracketless-smart-pointer.C`).

Lexing decides: `x.name! != y` is a bracketless call followed by `!=`;
`x.name!= y` and `x.name!=y` have the token `!=` and are the comparison
`x.name != y`; `x.name! = y` is a bracketless call followed by `=`;
`x.name![0]` is the bracket form with arguments `0` (write `(x.name!)[0]`
for a subscript of the expansion). `1.plus!(2)` is not supported: `1.plus`
is one pp-number.

For a chain, the expansion of the first call is the receiver text of the
second: `r.await!.unwrap_or_co_return!()` needs `await` to expand to
`(co_await (\(receiver)))`; without the outer parentheses the receiver of
the second call would be `(r)` (`bracketless-coroutine.C`).

### 5. coroutines.cc

`co_return` inside a statement expression that also contains a
`co_await` (`({ auto&& t = (co_await x); if (!t) co_return {}; *t; })`)
was an ICE in the gimplifier, also in released GCC: such a statement is
handled as one expression and its inner statements were never walked.
`co_return_in_expr_walker` lowers them after `maybe_promote_temps`.
Needed by `bracketless-coroutine.C`.

### 6. Measurements

Operator chain `(v0 + v1 + ... + vn).v` with
`operator+` -> `V{(\(r)).v + (\(a)).v}` (`/opt/p3294/scratch/r5/genop.py N`,
`-fsyntax-only`, -O0 compiler), user time / peak memory, two runs:

    n=0     2.0 - 2.1 s   105.9 MB   (header and declarations only)
    n=8     1.8 - 2.2 s   106.0 MB
    n=32    2.1 - 2.3 s   106.4 MB
    n=64    2.2 - 2.3 s   107.1 MB
    n=128   2.1 - 2.5 s   109.8 MB

Time is flat (the parse cache makes each left operand one pre-parsed
token). Memory has a small quadratic term: the implementation is handed
the token text of the left operand, which is the expansion so far and
grows with n (about 17 KB per operator up to n=32, 42 KB at n=128).

Receiver chain of the round 2026-12-01 b (`xs.stream!{}` + n times
`.map!{ v => v + 1 }` + `.collect<std::vector>!{}`), same compiler:

    n=0     3.9 s   155 MB
    n=8     5.3 s   179 MB
    n=32   11.0 s   256 MB
    n=64   19.7 s   366 MB

Still linear (before the round: 179 / 254 / 358 MB; the machine was
loaded during the run, times of the earlier table were the quietest of
three).

## Round 2026-12-02 c: operator macros in templates, no escaping, source text, lex-only, native_result

User decisions of 2026-12-02 (`recon/milestones-r1.md`, last sections).

### Expansion order (decision)

100078. The preprocessor runs first, over the whole translation unit, before
   anything of ours. A token sequence literal and the arguments of a macro
   call hold tokens after preprocessing.
100079. Text made at compile time is never preprocessed: `std::meta::tokenize`
   and the text a native function returns are lexed only.
100080. Our macros expand outer first. The arguments of a call are passed raw
   (macro calls in them are not expanded first); the result is spliced
   where the call was and scanned again there, so macro calls in it
   (`tokenize("inner!(41)")`) are expanded in the context of the original
   call.
100081. `native_call` is one expansion of our kind: source text in, text out,
   lexed, and the tokens go through 3 when they are parsed.

### Lex-only text (item D)

- `lex_text_into_tokens` (used by `tokenize`, `native_call` and the
  re-lex check of `source_text_of`) calls `c_cpp_lex_only (parse_in, true)`
  before the first token and `(…, false)` after `CPP_EOF`. The function is
  at the end of `gcc/c-family/c-ppoutput.cc` (a file that includes
  libcpp's `internal.h`): `state.prevent_expansion++` (no macro expansion,
  builtin macros like `__LINE__` included) and `state.parsing_args = 1`
  (libcpp's state while it looks for the `(` of a function-like macro: a
  `#` at the start of a line is a token, not a directive, and the end of
  the buffer does not continue in the buffer below); switching off
  restores both and pops the buffer.
- So `tokenize("MAX + 1")` is the identifier `MAX`, `+`, `1`; `MAX` is
  looked up as a C++ name where the tokens are parsed. A `#` is the token
  `#`, which the C++ lexer rejects ("stray '#' in program").
- Tests: `tokenize-no-preprocess.C` (the `LIMIT` case with three
  definitions around the macro, `MAX + 1`, `__LINE__`, `inner!(41)`,
  newlines and comments), `tokenize-no-preprocess-2.C` (`#`), `tokenize.C`
  (rewritten section).

### `stringize` is removed; `display_string_of`; `source_text_of` (item C)

- `std::meta::stringize` (both overloads) is gone. In its place, for
  debugging only: `consteval string_view display_string_of(token_sequence)`
  and `display_string_of(token)`, with exactly the text `stringize` gave
  (spacing as described in M2; entity tokens as `^^` and a qualified name,
  value tokens as literals). No promise that the text parses again.
  `__builtin_token_stringize` keeps its name. P2996's
  `display_string_of(info)` is unchanged.
- `source_text_of(ts)` returns the text of a sequence that is **one piece
  of source text** and throws `std::meta::exception` ("the token sequence
  is not one piece of source text") otherwise; there is no fallback.
  `__builtin_token_source_text` returns a null pointer for "not one piece"
  and the library throws. An empty sequence has the text `""`.
- "One piece" as implemented (`token_seq_source_text`):
  - no token made by the compiler: no entity or value token (from an
    interpolation or `reflect_constant`), no pragma token;
  - if no token comes from a preprocessor macro expansion: all tokens are
    in one file, in ascending order, and the text of the file from the
    first to the last token lexes (lex-only) to the same tokens. The
    result is that text as written, with its whitespace, newlines and
    comments. Tokens from `tokenize`, `id`, `str_lit` are located at their
    call and fail this; a concatenation or a `subseq` that leaves a token
    out fails the re-lex; a `subseq` or `split_commas` piece is one piece;
  - if some token comes from a preprocessor macro expansion: the tokens
    have to be a run of consecutive tokens of the translation unit as the
    preprocessor delivered it (`token_seq_contiguous_p`: a map from
    location to index over a snapshot of the main token buffer,
    `main_lexed_tokens`, kept with `-ftoken-injection`). The result is the
    text after preprocessing, spaced as `display_string_of` does: there is
    no written text to return. `source_text_of(^^{ MAX + 1 })` is
    `100 + 1`; macro arguments `MAX + TWICE(3)` give `100 +((3) * 2)`;
    the example's `^^{ SHADER_PATH }` gives the string literal.
- Consequences: `^^{ a EMPTY b }` with `#define EMPTY` has no expanded
  token, so it takes the first path, and the written text `a EMPTY b`
  does not lex to `a b` any more (lex-only): not one piece. Assert-style
  macros that print `source_text_of(args)` keep working: macro arguments
  are one piece.
- `native_call(fn, ts)` passes `source_text_of(ts)`; the library calls
  `source_text_of` first, so the same exception is thrown for an argument
  that is not one piece (`native-call-not-source.C`).
- Tests: `source-text-of.C` (new), `macro-query-source-text.C` (exception
  instead of fallback), `display-string-of.C` (was `stringize.C`),
  `print-display-string.C` (was `print-stringize.C`); every other use of
  `stringize` in `token-injection/`, `token-reflections/` and the contrib
  example was renamed.

### `native_result` (item E)

- `<meta>`: `struct native_result { bool ok; const char* text; };`
  (standard layout, these two members). A native function is
  `std::meta::native_result fn(const char* arg)`: no library type crosses
  the boundary, so the library can be built by any compiler or language
  that has the C ABI of the host. `arg` is `source_text_of` of the
  argument, NUL-terminated, valid during the call.
- `extern "C"` declarations are looked up by their plain name
  (`dlsym`/`GetProcAddress` of the identifier); C++-linkage declarations
  by the Itanium mangled name (which does not contain the return type, so
  the signature is checked on the declaration).
- Failure: the builtin (`__builtin_token_seq (10, …)`) returns a sequence
  of one marker token (`CPP_OTHER` at `BUILTINS_LOCATION`, the message as
  its value; `native_failure_p`); `native_call` in `<meta>` asks with
  `__builtin_token_query (5, r)`, gets the message with
  `__builtin_token_source_text (r)` and throws
  `exception(message, fn)`. An uncaught one is diagnosed at the call like
  any exception of a macro.
- ABI: x86-64 SysV returns the 16-byte struct in rax/rdx; checked with a
  library compiled by the system `gcc` as C (`_Bool ok; const char *text`)
  and with the example (C++). Win64 returns it through a hidden pointer;
  the call is made through the real function pointer type, so the same
  source is right there; that path was compiled by nobody in this round
  (it has no `_WIN32`-specific line).
- Example (`contrib/token-injection/example`): `macros.h` declares
  `embed_file` as `extern "C"` and `make_getters` with C++ linkage, and
  defines its own `native_result` when it is compiled without reflection
  (the library); `embed_file` fails for a file it cannot open; CTest
  `missing_file` compiles `missing.cpp` and expects the message
  ("embed_file: cannot open no-such-file.glsl") as a compile error.
- Tests: `native-call-signature.C` (rewritten), `native-call-extern-c.C`
  (symbol `c_fn` and `_ZN1n6cxx_fnEPKc`), the other `native-call-*.C`
  adapted.

### No escaping the parent entity (item B)

- Rule: the `}` that ends a function body, a class body or a namespace
  body may not come from a macro expansion unless the `{` it matches
  comes from the same expansion or from one nested in it. Inside one
  entity, braces may be unbalanced across expansions (`obrace!() … cbrace!()`),
  an expansion may be a whole definition, and an expansion may open a
  definition that the source closes.
- `cp_parser_check_macro_escape (parser, open, what)` is called at the
  closing brace in `cp_parser_compound_statement` (function bodies only),
  `cp_parser_class_specifier` and `cp_parser_namespace_definition`: error
  "the expansion of macro %qE closes the %s in which the macro is called"
  if the `}` token is in an injected buffer and the `{` is not in that
  buffer or one of its descendants (`.parent` chain). A lambda body is a
  function body for this rule. Blocks, initializers and enum bodies are
  not checked.
- Templates: the rest-of-block deferral delimits its region by the braces
  of the source at the definition. If the scan reaches the end of the
  file: error "the rest of the block after this macro call, which waits
  for the instantiation, cannot be delimited: no '}' in the source closes
  the block …" (and a note at the function when its body ends at the end
  of the file). If at instantiation the expansion ends the deferred
  region with a `}`: error "the expansion of macro %qE closes the block
  in which the macro is called; in a template, the part of a block that
  waits for the instantiation cannot be left by an expansion". So in a
  template an expansion that waits for the instantiation cannot close a
  block opened before it, although the same is fine outside a template;
  macros that do not wait (`obrace!()` without a dependent receiver) are
  expanded at the definition and may.
- Tests: `macro-escape-ok.C`, `macro-escape-neg-1.C` … `-6.C`,
  `defer-block-neg-2.C`.

### Operator macros in function templates (item A, "option 3")

Problem: `a++ * 2` with a type-dependent `a` is a tree at the definition.
If the instantiation selects an annotated `operator++`, the expansion
could only replace the `a++` node: `(a.v + 1) * 2` instead of
`a.v + 1 * 2`.

- At the definition (`cp_parser_statement_or_defer`): if parsing a
  block-level statement of a function template recorded a dependent
  operator site (`late_operator_exprs` grew), a marker statement is put
  before it: an `EXPR_STMT` of a `MACRO_EXPR_CALL` whose
  `late_macro_entry` has `mark_p`, `op_start` (first token of the
  statement) and `op_close` (the token that ends the statement sequence;
  filled in by `cp_parser_statement_seq_opt`). Tokens are referred to in
  the pristine main buffer; if start and end are in different buffers
  (the statement is in an expansion) they are copied at once (`toks`).
  A function template without such a statement gets nothing.
- At the instantiation (`tsubst_stmt`, `STATEMENT_LIST`): a marker opens
  a frame (`cp_operator_mark_begin`) for the statement after it. If
  `cp_operator_macro_instantiate` selects an operator macro while a frame
  is open (`cp_operator_mark_hit`), it returns `error_mark_node`, sets
  `cp_operator_abandon_fn` and from then on `tsubst_expr` /`tsubst_stmt`
  return at once for that function; diagnostics are buffered and
  `errorcount` is bumped for the time (some `finish_*` assert
  `seen_error ()` on an erroneous operand). After the statement,
  `cp_operator_mark_end` discards the buffered diagnostics, removes the
  statements the abandoned substitution added to the list and the local
  bindings it made, and parses the tokens from the marked statement to
  the end of the block with `cp_late_parse_expression (…, 1)`, the
  rest-of-block mode of the previous round: template arguments bound,
  locals of the instantiation visible, loop and switch context kept, the
  operator expansion spliced. The rest of the `STATEMENT_LIST` is skipped.
  Nothing of the abandoned statement stays: no partial tree.
- An instantiation that selects no operator macro substitutes the trees
  as always (markers are `void_node`); the definition is checked in two
  phases as always.
- Innermost block: the frame belongs to the `STATEMENT_LIST` being
  substituted, so in `for (…) { …; n += a++ * 2; }` only the rest of the
  loop body is parsed again; a statement inside a larger statement
  (`if (c) return a++ * 2;`) is parsed again from the block-level
  statement that contains it. Lambda bodies have their own blocks.
- Without a frame (mem-initializers, default member initializers, default
  arguments, variable templates; the condition of an
  `if` is inside a statement and so has one) the old behaviour stays: the
  expansion is one expression.
- Tests: `operator-template-reparse.C` (run: `w5++ * 2 == 7` outside and
  `g1(w5) == 7` inside, binary, unary, subscript, compound assignment,
  statements before and after, nested block with `break`, unbraced `if`,
  lambda, member of a class template, deduced return type, the same
  template with and without a macro), `operator-template-reparse-2.C`
  (errors at definition and at instantiation).

## Round 2026-12-02 d: fixes from the combination test

Reproducers were in `/opt/p3294/scratch/combo`; each fix has a test.

### `decltype` of a macro call (KNOWN_ISSUES 49, decltype part)

Rule: the operand of `decltype` is what the spliced tokens are. An
unparenthesized id-expression or class member access gives the declared
type: `decltype(name_a!())` with the expansion `a` is `A`,
`decltype(a.getv!())` with the expansion `(a).v` is `int`; parentheses in
the source count (`decltype((a.getv!()))` is `int&`).

- At the parse (`cp_parser_decltype_expr`): GCC first tries an
  id-expression, then a class member access, then a full expression, each
  from the first token of the operand. A macro call was only expanded in
  the third attempt, so the expansion was always "an expression". Now, if
  the operand has `name !` in it (a token scan up to the closing
  parenthesis), the operand is parsed once tentatively as an expression
  before the three attempts. Splices are done on the token stream and
  stay when the tentative parse is abandoned, so the attempts see the
  expanded tokens. Cost: the operand is parsed twice; a hard error in it
  is given twice (as GCC does for `decltype((b).nosuch)` anyway).
- At an instantiation (a call that waits, outside of a block of a
  function template: trailing return type, member declaration, alias
  template): `tsubst` of a `DECLTYPE_TYPE` whose operand is a
  `MACRO_EXPR_CALL` not in parentheses (`warning_suppressed_p
  (OPT_Wparentheses)`, which is how `finish_parenthesized_expr` marks an
  expression) sets `cp_late_decltype_mode` to 1;
  `cp_macro_expr_instantiate` hands it to the parse of this call's
  expansion only, and `cp_late_parse_cache` then parses the tokens with
  `cp_parser_decltype_expr` (the operand ends at the end of the tokens,
  `cp_decltype_operand_ends_at_eof`) and reports back whether it was an
  id-expression or member access (mode 2) or not (3), which replaces
  `DECLTYPE_TYPE_ID_EXPR_OR_MEMBER_ACCESS_P`.
- Inside a block of a function template nothing was needed: the statement
  waits as tokens.
- Tests: `decltype-macro.C`.

### Function parameters in a trailing return type

`template <class T> auto f(T t) -> decltype(t.getv!())`: the call waits
for the instantiation, where its expansion `(t).v` is parsed by name, and
no parameter `t` exists while the declaration is substituted.

- At the call, `cp_macro_parms_in_scope` records the named `PARM_DECL`s
  of the enclosing `sk_function_parms` binding levels in
  `late_macro_entry::fn_parms` (only outside of a function body).
- At the instantiation, `macro_parm_scope` opens an `sk_function_parms`
  scope and pushes a copy of what `tsubst_expr` gives for each parameter
  in an unevaluated context: the stand-in `PARM_DECL` that `tsubst` makes
  for a parameter named in a late-specified return type (a copy, because
  `pushdecl` chains the declaration). Parameter packs are not pushed.
- `noexcept(noexcept(t.m!()))` works the same way.
- A `MACRO_EXPR_CALL` is printed as written (`decltype (t.getv!())` in a
  candidate note; `cp_macro_call_parts`, `error.cc`); brackets are always
  shown as `()`.
- Mangling (`mangle.cc`): a waiting call in a signature is the vendor
  extended expression `u<n>__macro_call<N>E`, N being the number of the
  call in the translation unit. (Replaced: "Stable mangling of waiting
  macro calls" below.)
- Tests: `decltype-macro.C`, `decltype-macro-neg.C`.

### `source_text_of`: directives and empty macros

"One piece" is now decided in this order (`token_seq_source_text`):

100082. the text as written, if all tokens are in one file in order, none
   comes from a preprocessor macro, and the text between the first and
   the last lexes to the same tokens (`token_seq_written_text`); the
   diagnostics of that lexing are discarded (they leaked: "stray '#'");
100083. otherwise, if no token is made by the compiler and the tokens are a
   run of consecutive tokens of the translation unit after preprocessing:
   the text of the tokens, spaced as `display_string_of` does. This
   covers tokens from preprocessor macros (as before), a directive
   between the tokens (`#if 0 ... #endif` in a macro argument: `x + z`)
   and an empty preprocessor macro (`a EMPTY b`: `a b`);
100084. otherwise the exception.

The run is compared by token kind and location: the pure location for a
token that went through an expansion (it has a marked location, below),
the location as it is otherwise (a `tokenize` token has the location of
the call with its range, which is not a source token's). Test:
`source-text-directive.C`.

### Lex-only text: diagnostics

- While `tokenize` or a native result is lexed, libcpp's diagnostic
  callback is replaced (`c_cpp_lex_only`, `lex_only_diagnostic`):
  warnings and pedwarns are dropped (the one for `__VA_ARGS__` came out
  located in `<meta>`); errors of the lexer are given at the place where
  the text is made.
- `c_lex_with_flags` gives the tokens of such text that place as location
  from the start (`c_lex_text_location`), so its own errors ("stray '#'",
  "missing terminating \" character") are not at line numbers after the
  end of the file.
- Test: `tokenize-no-preprocess-3.C`.

### `@` as a token

The decorators round made `@` a token with `-fmetaclass`; that includes
token sequence literals and `tokenize`. `decorators/tokens-at.C` pins
that a decorated declaration can come from a literal injected at
namespace scope, from `tokenize`, from a macro and from a decorator.

### Diagnostics

- **Ranges across an expansion.** A token of an expansion keeps the
  location where it is written, so the range of `hundred!() == 200`
  started in the macro's literal. `cp_materialize_injection` now gives
  every token of the injected buffer number N a location marked with N + 1
  in the discriminator field of an ad-hoc location
  (`cp_expansion_location`: same place and range, three ad-hoc entries per
  token so that the start and finish of the range are marked too).
  `make_location (caret, start, finish)` calls `make_location_hook`
  (`input.cc`), which the C++ front end sets to `cp_make_location`: if
  the three locations are not of one buffer, start and finish are
  replaced by the call site of the expansion they are in (following
  `injected_buffer::site` outwards) until they are in the caret's buffer;
  if that cannot be (the caret is in an expansion and the start is
  outside: the `+` of `1 plus1!()`), the range is the caret alone, so an
  error for that `+` stays in the literal and the range of
  `1 plus1!() == 3` starts at `plus1`. A range of one buffer keeps the
  mark. Expanded file, line and column of a token
  are unchanged, so all other diagnostics are as before.
  `assign_discriminator` (`tree-cfg.cc`) removes the mark instead of
  asserting that there is none. Test: `expansion-range.C`.
- **Injected tokens that close their scope**
  (`cp_parser_require_end_of_injection`): a `}` left over is reported as
  "injected tokens close the class definition in which they are
  injected" (or namespace definition, function definition; "the expansion
  of macro ... closes ..." if the buffer is a macro's); at global scope
  "unexpected '}' in injected token sequence". Test: `inject-escape.C`.
- **Exception in the innermost macro of a chain**: while the
  implementation of a macro called inside another expansion is
  evaluated, `cp_macro_evaluating_name`/`_site` are set and
  `maybe_print_injection_context` puts "in expansion of macro 'inner'"
  first. `input_location` is the call during the evaluation, so the error
  is at the call, not at its `)`. Not for a call at the outermost level
  (the error is at the call already, and no note is added to the existing
  diagnostics). Test: `macro-exception-chain.C`.

### Small items

- ICE for `erroneous.name!` (bracketless, object is `error_mark_node`):
  `cp_parser_macro_call` no longer looks for a token sequence constant
  member in that case. Test: `bracketless-neg-receiver.C`.
- `std::meta::has_definition(info)`: for a function, member function,
  constructor, destructor or function template; throws for anything
  else. True if a definition is visible where it is evaluated:
  `DECL_INITIAL` set (also while the function is being defined), deleted,
  defaulted (implicit special members included), or a member function
  defined in its class whose body is saved for the end of the class
  (`DECL_PENDING_INLINE_P`). For a specialization that is not
  instantiated, the template's definition counts. Implemented as
  `__builtin_token_query (6, r)` (no `metafns.gperf` entry).
- `function_body_of` for a member function whose body is not parsed yet
  throws "the body of 'f' is not parsed at this point; member function
  bodies are parsed at the end of the class". Test:
  `token-reflections/has-definition.C`.

## X2: `class(metafn) Name { ... }` (project extension)

> **Superseded** by "Decorators on the open entity" (branch
> `open-entity`): no prototypes; kept for history.

**Superseded syntax**: `class(metafn)` was replaced by decorators
(`@metafn struct Name`), section "X2 round 1" at the end. The
machinery below is what decorators use for classes.

Branch `x2-metaclass` on the integration tip `222ff182686`. Plan §3.4,
milestones row X2, with the user decisions of 2026-12-02 (any callable
constant expression, chains, class templates per instantiation, no
metafunction on tokens).

Flag: `-fmetaclass`. It implies `-ftoken-injection` (so `-freflection`)
and defines `__cpp_impl_metaclass=202612L`. Without the flag `class(` is
the old syntax error.

### What exists

| Construct | Status |
|---|---|
| `class(e) Name { body };`, also `struct(e)` and `union(e)` | `body` is parsed as a hidden prototype class; `e(^^prototype)` is constant-evaluated; the resulting tokens are parsed as the member-specification of the real class `Name` |
| `class(a, b, c) Name { }` | a chain: the result of `a` is parsed as a second hidden prototype that is passed to `b`, and so on; the result of the last one is the body of `Name` |
| `e` | any assignment-expression that can be called with one `std::meta::info` and whose result converts to `std::meta::token_sequence`: a function, an overload set, a template-id, a qualified name, `&f`, a callable object, a variable template of a callable (`with_mixins<A, B>`), `cond ? f : g` |
| head extras | attributes, `final`, `alignas`, base-clause: apply to every prototype and to `Name` |
| declarators after `}` | declare objects of the real class (`struct(m) V { } v, *p;`) |
| nested and local classes | work (a local class in a function template does not, below) |
| `template <...> class(e) Name { body };` | per instantiation: `body` is parsed as a prototype for the specialization, `e` runs, the result becomes the members of the specialization |
| `member_specification_tokens_of(class_definition_of(proto))` (with `-ftoken-reflections`) | works for every prototype, also those parsed from tokens (second and later stages of a chain, prototypes of class templates); `base_clause_tokens_of` and `class_key_of` likewise |
| `class(e) Name;`, `struct(e) X* p;` | error "'class(...)' must be followed by a class definition" |

Exit examples, all run tests in `g++.dg/metaclass/`: `exit-interface.C`
(P0707 interface), `exit-value.C` (private data, constructor from all
members, getters, defaulted `==` and `<=>`), `exit-mixins.C`
(`with_mixins<Counted, Named>` as a variable template of a callable,
copying with X1), `exit-chain.C` (`class(value, value_check)`; the second
checks the first's output and returns
`member_specification_tokens_of(class_definition_of(proto))` unchanged),
`exit-template.C` (`template <class T> struct(value) Box`).

### Where things happen (`cp/parser.cc` unless said)

- **Class-head** (`cp_parser_class_head`): after the class-key, with the
  flag and a `(` next, `cp_parser_metaclass_head` first scans ahead for a
  `{` after the matching `)` and the rest of the head. Without one it
  fails the tentative parse, and `cp_parser_elaborated_type_specifier`
  reports the error and skips the `( ... )`. With one it commits, parses
  the comma-separated assignment-expressions and copies the class-key, the
  rest of the class-head and the `{` as tokens (not yet parsed, so as
  written). The result (a `TREE_VEC`) is pushed on `metaclass_heads`, a GC
  root. The name must be an unqualified identifier. For a non-template
  head `cp_metaclass_make_prototype` replaces `xref_tag`: a class type
  with an implicit typedef named `Name`, whose context is a reserved scope
  inside the current scope (`cp_metaclass_reserved_scope`, below), never
  pushed into any scope.
- **Reserved scopes** (user decision 2026-12-02, so that prototypes do not
  mangle like the real class or like each other):
  - namespace scope `ns::Point`: the prototype is
    `ns::__details_metafunction_generated::__N::Point`. The reserved
    namespace is made on demand with `push_namespace` and is not public
    (`TREE_PUBLIC` 0, so everything in it has internal linkage, as in an
    unnamed namespace, but there is no using-directive);
    `__N` is a new namespace per prototype (counter per translation unit),
    so every chain stage and every class template specialization has its
    own. `members_of` of a namespace skips the reserved namespace
    (`namespace_members_of` in `reflect.cc`);
  - class scope `Outer::Inner`: a complete empty class
    `Outer::__details_metafunction_generated_N` (a class type with an
    implicit typedef, context `Outer`, defined with no members) holds the
    prototype. It is not a member of `Outer` (not in `TYPE_FIELDS`, so not
    in `members_of`, no effect on layout) and its name is bound nowhere;
  - block scope: unchanged, the function is the context; the local
    discriminators already give the prototype and the real class different
    manglings.
  Lookup from the written body is unchanged: the reserved scopes are
  nested inside the scope of the definition (the namespace, or `Outer`
  through the nested-class chain when member function bodies are parsed
  late). `identifier_of(proto)` is still `Name`; `parent_of(proto)` is the
  reserved scope (`__N`, or the wrapper class); `display_string_of(proto)`
  shows the full path. Mangled examples (`mangle.C`):
  `geo::__details_metafunction_generated::__0::Point::f()` (local symbol)
  beside `geo::Point::f()` (weak), `Outer::__details_metafunction_generated_3::Inner::f()`.
  Argument-dependent lookup for a prototype type looks in the reserved
  namespace, not in `ns`.
- **Class-specifier** (`cp_parser_class_specifier`): unchanged for the
  prototype, which is parsed in place from the written tokens (so X1
  records its member-specification, bodies, default arguments and NSDMIs
  as for any class). At the end `cp_parser_metaclass_finish` runs the
  chain (`cp_metaclass_run`, `cp_metaclass_apply`) and parses the real
  class (`cp_parser_metaclass_class`): the tokens
  `class-key head { result } ;` are materialized like an injection
  (`cp_materialize_injection`, so entity tokens work and diagnostics get
  the note "in token sequence injected here" at the class-key) and
  `cp_parser_class_specifier` is called again on a pushed lexer. The real
  class is therefore declared exactly like a class written there:
  `xref_tag` finds a forward declaration, a second definition is a
  redefinition error, member function bodies wait for the outermost class.
  Its type is what the class-specifier returns. An intermediate prototype
  is parsed the same way with `metaclass_hidden_next` set, which makes the
  next class-head declare a hidden prototype.
- **Call**: `cp_metaclass_apply` is the macro evaluation of M4/M8 with one
  argument: `finish_call_expr (e, {^^proto})` (no ADL), the implicit
  conversion to `std::meta::token_sequence` a return statement would do,
  `cxx_constant_value`, `token_seq_of_value`. `input_location` is the
  class-key, so "uncaught exception", conversion and overload errors are
  reported at the class.
- **Class templates**: the head of `template <class T> class(e) Box` is
  parsed normally (the template, its bases); the body is not parsed: its
  tokens are copied (`TREE_VEC_ELT (info, 2)`), the pattern is defined
  empty, and the pattern is recorded in `metaclass_templates`.
  `instantiate_class_template` (`pt.cc`) treats such a pattern like one
  with a consteval block: `cp_begin_class_instantiation_injection` binds
  the parameter names; then, before `pushclass`, `cp_metaclass_instantiate`
  parses `class-key head { written body } ;` with a parser of its own as a
  hidden prototype (non-dependent code, parameter names meaning the
  arguments), substitutes the arguments into the metafunction expressions,
  runs the chain; after the walk of the pattern (so that the
  injected-class-name of the specialization exists)
  `cp_metaclass_inject_members` parses the result with
  `cp_inject_into_class_instantiation`. The late passes and the lazy
  member function bodies are M6's.
- **X1**: `metaclass_proto_tokens` maps a prototype parsed from tokens to
  its member-specification (the previous stage's result as returned, or
  the copied written body) and its base-clause (the copied head after the
  first top-level `:`); `token_reflection_of` kinds 5 and 7 and
  `token_reflection_class_key` look there first.

### Decisions

| Point | Choice |
|---|---|
| The expression | Anything callable with one `info` (user decision); called as `e(^^proto)` without ADL; the result converts to `token_sequence` implicitly (a `string_view` does not). A `constexpr` function that returns `token_sequence` is already ill-formed by itself (consteval-only type) |
| Empty list `class()`, trailing comma `class(a,)` | Syntax errors (an assignment-expression is required) |
| Base-clause, attributes, `final`, `alignas` | Written once, applied to the prototypes and to `Name`: the copied head is parsed again for each class, in the same scope. The written body can use base members; `bases_of(proto)` sees them. The returned tokens cannot add to the head (they are a member-specification) |
| Access in the returned body | Starts at the default of the class-key; access specifiers of the prototype are not carried over (the metafunction writes `public:` or asks `is_public`) |
| The prototype | A complete class named `Name` (`identifier_of(proto) == "Name"`), in a reserved scope inside the scope of the definition (`parent_of` is that reserved scope, see "Reserved scopes"), not found by any name lookup, not a member of any scope a user can see (`members_of` of the namespace or class does not list it or its reserved scope). Inside the written body `Name` is the prototype's injected-class-name, so a constructor `Name(int)` can be written there. Reflections of it are not remapped (user decision); the prototype can escape (`using proto_type = \(proto);`) and is an ordinary class then |
| Side effects of the written body | Happen once, for the prototype: a `static_assert` is checked, a friend befriends the prototype and takes the prototype's type, instantiations stay |
| Member function bodies of the prototype | Parsed before the metafunction runs when the definition is not nested in another class; inside a class they wait for the outermost class as always, so the metafunction sees declared-only functions |
| The real class `Name` | Declared and defined where the definition was written, after the chain; while the metafunctions run, `Name` is only declared if it was forward-declared |
| An error in a metafunction (exception, non-constant, bad result) or in a stage's tokens | Reported at the class-key (exceptions like macro errors: "uncaught exception ..."); the chain stops and `Name` is defined with an empty body, so later uses do not cascade |
| Errors in returned tokens | At the token in the metafunction's literal, with "in token sequence injected here" at the class-key. Also for errors in the head of the real class (redefinition), because it is parsed from the copy |
| Unions, enums | `union(e)` works; `enum(e)` is a syntax error |
| Unnamed, qualified name, template-id (explicit or partial specialization) | Error "a class defined with 'struct(...)' must be named by an unqualified identifier" |
| Templated entities | A primary class template (also a member template of a non-template class) is supported. A member class of a class template and a local class of a function template: `sorry` |
| Class templates: what the prototype is | **The written body parsed again for each specialization with the parameter names bound** (as M6 injected tokens), not an instantiation of a template prototype. Same members and types for the metafunction; but the prototype is a plain class (`template_of(proto)` throws, `identifier_of` is `Box`), the written body is checked only when a specialization is instantiated (never if none is), names in it are looked up at the point of instantiation, and `Box<U>` inside the written body does not name the template (inside the prototype `Box` is the prototype). Making a hidden class template whose name is not bound would touch `push_template_decl`; not done |
| Class templates: the metafunction expressions | Parsed in the template, substituted with the arguments at each instantiation (`class(with_mixins<T>)` works) |
| Class templates: the returned tokens | Members of the specialization, parsed as M6 parses injected members (non-dependent; template parameter names usable; member function bodies parsed when used) |
| X1 on prototypes | Every prototype has `member_specification_tokens_of` / `base_clause_tokens_of` / `class_key_of`. Only a non-template first-stage prototype written in the main buffer also has the per-member queries (`function_body_of`, `default_initializer_of`, ...); the others throw as for any class parsed from tokens (KNOWN_ISSUES 141). The real class is parsed from tokens: `class_definition_of(^^Name)` throws |
| Intermediate prototype tokens | The result of the previous stage as it was returned (entity tokens are still reflections, so copying them on gives the same entities) |
| M10 `declaration_of` of a prototype member | A semantic clone: types in it still mean the prototype (plan §3.4); `proto-is-separate.C` asserts it |

### Tests

`g++.dg/metaclass/`: the five exit tests (`exit-interface.C` is the draft
of that name), `template.C` (substituted metafunction expressions, a
chain, X1 on the prototype of a specialization, a dependent base, a member
template), `mangle.C` with `mangle-tu2.cc` and `mangle.h` (two
translation units in which prototypes and real classes, chain stages and
two specializations emit symbols), `reserved-scopes.C` (where prototypes
live, `members_of`, `identifier_of`), and the other eleven drafts of
`tests-draft/x2` adapted to the decisions above (unions, class templates,
`&f`, `(f)`, lambdas and other callables are now accepted; a `constexpr`
metafunction and a function pointer variable were dropped because they
are ill-formed before X2 is involved; errors in returned tokens are
expected in the literal with the note at the class; `declaration_of`
keeps prototype types; two test bugs fixed: a non-`constexpr` getter and
a non-`constexpr` variable used in `static_assert`).

### After the merge of the mainline round 2026-12-02 b

Merged without code conflicts. X2 walks tokens only with
`cp_lexer_peek_nth_token`, which follows the splice jumps, and parses the
prototypes and the real class with the ordinary class-specifier, so
splicing needed nothing in X2. Checked by `metaclass/integration-macros.C`:

- Spliced macro calls in the written body (also in type position,
  `int_ty!() a;`) and in the returned tokens. With
  `member_specification_tokens_of`, the real class gets the body as
  written (X1's pristine tokens), so the same calls are expanded again
  there.
- In a class template the written body is re-parsed per specialization as
  non-dependent code, so its macro calls are not deferred; a member
  function template whose body has a type-dependent receiver call defers
  the rest of its block (rest-of-block deferral), in the prototype and in
  the real class, for non-template and template `class(metafn)` classes.
- "Macro declared after the template": copied tokens keep their source
  locations, so a raw-token macro declared after the `class(metafn)`
  definition and used in a deferred region of the real class's member
  template is rejected at its instantiation, as in an ordinary template.
  The prototype's member templates are never instantiated, so the error
  appears once.

## X2 round 1: decorators `@E declaration` (replace `class(metafn)`)

> **Superseded** by "Decorators on the open entity" (branch
> `open-entity`): decorators run on the real open entity, there is no prototype, no
> reserved scope and no replacement; the grammar, the lexing of `@` and
> the places where decorators are recognized are unchanged.

Branch `decorators` on the mainline tip `453c07dc650`, user decisions of
2026-12-02. **The `class(metafn)` / `struct(...)` / `union(...)` syntax
is removed**; everything the X2 section above describes is reached with
decorators now, with the changes listed here. Where this section and the
X2 section disagree, this section is current. Tests: `g++.dg/decorators/`
(the former `metaclass/` directory, every test migrated).

Flag: still `-fmetaclass` (implies `-ftoken-injection`); it now means
decorators, and also makes the main buffer's pristine copy that
`declaration_tokens_of` reads. Macro `__cpp_impl_metaclass` unchanged.

### What exists

| Construct | Status |
|---|---|
| `@E1 @E2 ... declaration` | `E` is a postfix-expression (`@f`, `@ns::f`, `@with_mixins<A, B>`, `@make(1, 2)`; anything else in parentheses: `@(&f)`, `@(c ? f : g)`) called with one `std::meta::info`, giving a `token_sequence`, as for `class(metafn)` |
| order | `@a @b decl` is `a(b(decl))`: the decorator nearest the declaration runs first (Python). **Now the order written** (`@a @b decl` runs a, then b; "Decorators run in the order written") |
| replace | the written declaration is a hidden prototype; the last result is parsed where the declaration was written and may declare zero, one or several things (the decorator writes the class-key, the base-clause, the name) |
| classes, structs, unions | at namespace scope, class scope (nested classes) and block scope (local classes) |
| class templates | `template <class T> @value struct Box { ... };` (decorator after the template-head): transformed once per instantiation, as before |
| `@value template <class T> struct Box` | decorator before the template-head = transform the template itself: reserved, error "decorators that transform a template are not implemented yet" (the template is then declared without the decorators) |
| non-template functions | declarations and definitions at namespace scope; member functions at class scope (`scopes.C`); a decorator applies only to the declaration it follows, not to other overloads |
| alias-declarations | `@m using T = ...;` at namespace and class scope |
| `std::meta::declaration_tokens_of(info)` (with `-fmetaclass`) | the declaration of a decorated prototype as written after its decorators: a class with its head, body, declarators and `;`; a function declaration with `;` or a definition with its body; an alias-declaration with `;`. For an intermediate prototype, the previous decorator's whole result. Throws `std::meta::exception` for anything else |
| not implemented (error "decorators on X are not implemented yet") | variables, enumerations, namespaces; templates other than class templates (function and variable templates after the template-head; concepts and everything before a template-head); at block scope anything but a class |
| `sorry` | decorators inside a templated entity (a member of a class template, a local class of a function template) |

Exit examples (run tests): `exit-interface.C`, `exit-logged.C` (wraps a
function: re-emits its body with `function_body_of`/`body_tokens_of`
under `__logged_compute` and defines `compute` as a logging wrapper),
`exit-derive.C` (`@with_eq`: `declaration_tokens_of` + an `operator==`),
`exit-order.C` (`@append(1) @append(2)`), `exit-alias.C`,
`exit-template.C` (`template <class T> @value struct Box`), and the
migrated `exit-value.C`, `exit-mixins.C`, `exit-chain.C`.

### How it works (`cp/parser.cc`)

- **Lexing**: libcpp always made `@` a `CPP_ATSIGN`; `c_lex_with_flags`
  reported it as a stray character in C++. With `-fmetaclass` (and not
  Objective-C++, where `@` keeps its meaning) it is passed to the parser.
  Without the flag nothing changes ("stray '@' in program").
- **Where**: `cp_parser_declaration` (namespace scope),
  `cp_parser_member_declaration` (class scope) and `cp_parser_statement`
  (block scope) start `cp_parser_decorated_declaration` when the next
  token is `@`; `cp_parser_single_declaration` (the declaration after a
  template-head) takes decorators before a class-key and leaves them in
  `metaclass_pending` for the class-head.
- **The prototype is parsed in place** from the written tokens, inside a
  reserved scope that is entered around one ordinary declaration parse:
  at namespace scope `push_namespace` of the reserved namespace and a new
  `__N` (`cp_metaclass_push_reserved_namespace`), then
  `cp_parser_declaration`; at class scope a new reserved nested class is
  begun (`cp_metaclass_begin_reserved_class`), then
  `cp_parser_member_declaration`, then `finish_struct`. So the
  prototype is an ordinary class, function or alias of that scope, with
  its name; lookup from it reaches the enclosing scopes because the
  reserved scopes are nested in them; X1 records its parts (main buffer).
  `cp_metaclass_find_prototype` then picks what the declaration declared
  (a class before a function before an alias) and gives the "not
  implemented" errors for other kinds. At block scope a namespace cannot
  be entered: there the class-head makes a hidden class as before
  (`metaclass_pending`, `metaclass_hidden_next`).
- **The chain** (`cp_metaclass_chain`): each result but the last is
  parsed in a new reserved scope of the same kind
  (`cp_parser_metaclass_stage`) and the entity there with the
  prototype's name is the next prototype (error "the result of the
  decorator does not declare 'N'" if none). At block scope and in class
  templates every result but the last must be one class definition; its
  member-specification is parsed with the copied class-head as before
  (`cp_metaclass_run`, `cp_metaclass_class_body`).
- **The final result** (`cp_parser_metaclass_final`) is materialized like
  an injection and parsed with the loop of the scope: declaration-seq,
  member-specification or statement-seq. Diagnostics in it have "in token
  sequence injected here" at the first `@`.
- **Class templates** (decorator after the template-head): as before;
  each decorator's result must be one class definition, whose
  member-specification becomes the specialization's members (bases come
  from the template's head).
- **Declaration tokens**: `cp_pristine_tokens (first, last)` over the
  written declaration (pristine copies of the main buffer and of injected
  buffers are now made with `-fmetaclass` too), recorded in
  `metaclass_decl_tokens`; an intermediate prototype records the result it
  came from; a hidden prototype parsed from a copied head and body
  (template, block scope) records those tokens. Query: metafunction
  `__declaration_tokens`, `token_reflection_of` kind 9.
- **Errors**: a decorator that throws, does not give a `token_sequence`,
  or whose intermediate result fails stops the chain with the error at the
  first `@`; the declaration is then parsed **as written** (its recorded
  tokens) so that later uses do not cascade. Class templates get no
  members as before.
- `members_of` of a namespace and the "did you mean" suggestions skip the
  reserved namespace.

### Decisions

| Point | Choice |
|---|---|
| Grammar of `E` | postfix-expression (so `@f struct S`, `@f(1) int g()`, `@a<b> using T = ...` read naturally); other expressions in parentheses |
| `@` before or after the template-head | after: per instantiation (round 1); before: transform the template, reserved (user decision) |
| Result of the last decorator | declarations parsed at the place of the declaration; nothing is added implicitly (the decorator writes class-key, bases, attributes; `declaration_tokens_of` gives the original for re-emission) |
| Intermediate prototypes | the entity of the same name in the parsed result; other declarations of the result stay in its reserved scope |
| Declarators after a decorated class (`@m struct S { } s;`) | part of the written declaration: they declare an object of the prototype in the reserved scope; re-emitted with `declaration_tokens_of` they declare it for the real class (`class-head-extras.C`) |
| Member functions | supported as prototypes in a reserved nested class (their bodies wait for the outermost class, so the decorator sees declarations only) |
| Prototype of a function | a function in a reserved namespace with internal linkage; it can be called (`[: proto :](...)`); `function_body_of` works with `-ftoken-reflections` |
| `declaration_tokens_of` availability | with `-fmetaclass` (the only flag that makes prototypes) |
| ObjC++ | decorators are not available (`@` keeps its Objective-C meaning) |

### Known limits

KNOWN_ISSUES 204-207.

## X2 round 1 b: token reflections of code parsed from injected tokens

> **Superseded** by "Decorators on the open entity" (branch
> `open-entity`): the recording of X1 ranges in injected buffers stays; "decorated
> again in every outer stage" is moot (no stages).

Branch `decorators-2` on `d6ba443af39`, coordinator follow-up of
2026-12-02 (combination test t06: a decorated class nested in a decorated
class whose decorator copies the body).

- **Problem.** The outer decorator re-emits the outer body as tokens
  (`member_specification_tokens_of`, `declaration_tokens_of`); the inner
  definition is then parsed from that injected buffer, the inner decorator
  runs on a prototype parsed there, and X1 recorded ranges only in the
  main buffer, so `class_definition_of` threw "class has no definition
  written in this translation unit" for a class the user wrote.
- **Fix: every X1 range in an injected buffer is recorded too.**
  `token_refl_base (first, last, &base, &off)` maps a range that lies in
  the main buffer or in one injected buffer to indices into
  `token_refl_pristine`: the main buffer as before; for an injected buffer,
  its pristine copy (made at materialization, now also with
  `-ftoken-reflections`) is appended to `token_refl_pristine` the first time
  a range in it is recorded (`token_refl_injected_offsets`; the store is
  copied first if it is shared with M7's snapshot). The three places that
  turned pointers into indices use it: `cp_parser_note_tokens` (class
  member-specifications, base-clauses, function bodies, mem-initializer
  lists, default member initializers), the mem-initializer entries, and
  default arguments. All queries then work unchanged: `class_definition_of`,
  `member_specification_tokens_of`, `base_clause_tokens_of`,
  `class_key_of`, `function_body_of` / `body_tokens_of`,
  `member_initializers_of`, `default_argument_of`,
  `default_initializer_of`; `declaration_tokens_of` already read injected
  buffers. This also covers classes and functions made by
  `queue_injection` and by macro expansions (KNOWN_ISSUES 141, 193).
- The tokens are those of the injected buffer as materialized: an entity
  token is the `[: r :]` / `CPP_DECLTYPE` form the materialization made,
  not the original interpolation; copied user code comes back as written.
  A range that spans two buffers (a splice jump between its ends) is
  still not recorded.
- **Decision: a decorated declaration in a copied body is decorated again
  in every outer stage.** Each re-parse makes a new class (a new prototype
  in a new reserved scope and a new class from the result), so the inner
  decorator runs once per outer stage: for `@same @same struct Outer {
  @inner struct Deep { ... }; };` three times (in the written outer
  prototype, in the second outer prototype, in the real `Outer`). Only the
  last run's result is in the real class.
- Unchanged limit (KNOWN_ISSUES 204): in a class nested in another class
  the member function bodies are parsed at the end of the outermost class,
  so a decorator on the nested class cannot ask `function_body_of` of its
  member functions; a class parsed from a decorator's result at namespace
  scope can (`nested-copy.C`, `Top`).
- Test: `decorators/nested-copy.C` (t06 ported to `@`; two outer stages
  with all class queries; function body and default argument of a class
  parsed from a copy; a queued injection).

## X2 round 2: variables, function and variable templates, void decorators

> **Superseded** by "Decorators on the open entity" (branch
> `open-entity`): §1 (prototype variables, neutering) and §2 (transformed forms,
> discard and re-resolve) are gone: variables are decorated after their
> init-declarator, function/variable template specializations run their
> decorators for effects only (`cp_decorated_spec_used`); §3 was already
> superseded by "No void decorators".

Branch `decorators-2` (after "X2 round 1 b"), user decisions of
2026-12-02. Tests: `decorators/exit-variable.C`, `exit-fn-template.C`,
`exit-fn-template-signature.C`, `exit-fn-template-fallback.C`,
`exit-var-template.C`, `exit-formattable.C`, `exit-void-order.C`,
`neg-templates.C`.

### 1. Variables

- `@m int x = init;` at namespace scope, at class scope (static data
  members; a non-static data member works too, as a member of the reserved
  nested class) and at block scope.
- The prototype is parsed in place as before (reserved namespace, reserved
  nested class); at block scope inside a block whose statements are
  dropped (`do_pushlevel` / `do_poplevel`, result discarded), so the name is
  not visible afterwards and no code runs.
- **No storage, initializer not evaluated** (`cp_metaclass_neuter_variable`):
  the prototype variable is made an external declaration (`DECL_EXTERNAL`,
  not `TREE_STATIC`) and its varpool node is removed; the dynamic
  initializations of external variables are dropped at the end of the
  translation unit (`prune_vars_needing_no_initialization`). A constant
  initializer is still checked and folded by the parser (it is part of
  parsing the declaration); it is never run. Using the prototype in a way
  that odr-uses it gives an undefined reference.
- Reflection: `type_of`, `identifier_of`, `is_static_member`,
  `declaration_tokens_of` (the whole declaration with its initializer).
  `default_initializer_of` stays what X1 defines (non-static data members
  only).
- Chains: at namespace and class scope as for every kind; at block scope
  each intermediate result is parsed in another dropped block and the
  variable of the same name is the next prototype.

### 2. Function templates and variable templates (decorator after the template-head)

`template <class T> @m T f(T);`, `template <class T> @m constexpr T v = ...;`
(namespace scope). `@m template <...>` stays "decorators that transform a
template are not implemented yet". Member function templates and static
data member templates: "decorators on this kind of template are not
implemented yet".

- **Registration**: `cp_parser_single_declaration` takes the decorators
  after the template-head; when the declaration has been parsed it records
  the template (`decorated_templates`: decorators, the declaration as
  written after them, location). The template itself is declared as
  written.
- **Rule (user)**: overload resolution and deduction use the template as
  written. `build_new_function_call` (`call.cc`): when the selected
  candidate is a specialization of a decorated function template,
  `cp_decorated_transform` gives its transformed entity; the call is tried
  against it (`build_new_function_call` on that overload set with
  `tf_none`); if it works the call is built against the transformed entity,
  otherwise the candidate is marked not viable and `tourney` runs again
  among the remaining candidates, and so on.
- **The transformation** (`cp_decorated_transform`): the prototype is the
  specialization as GCC makes it for the selected candidate (its
  declaration is instantiated; its body is not needed: X1 gives the
  pattern's tokens). The decorators are substituted with the
  specialization's arguments and run on it; each result is parsed with a
  parser of its own in a new reserved namespace inside the template's
  namespace, preceded by tokens that bind the template parameter names to
  the arguments (`using T = int;`, `constexpr auto N = 3;`;
  `cp_decorated_bindings`), so the template's own tokens re-parse as the
  specialization. What the last result declares with the template's name
  (an overload set, a function template, a variable) is the transformed
  entity; earlier results give the next prototype the same way.
  `declaration_tokens_of(specialization)` is the template's declaration as
  written after the decorators (without the template-head).
- **Naming**: P2996 gives a specialization no identifier (it has template
  arguments), so decorators for templates use
  `identifier_of(template_of(f))` (the tests have a `name_of` helper).
- **(a) Caching**: one transformation per specialization and translation
  unit (`decorated_specializations`), reused by every later call, address
  and explicit instantiation; a failed transformation is cached as an
  error. A call that cannot use the transformed entity re-resolves without
  that candidate, for that call only. While a specialization is being
  transformed, a use of it (recursion through a qualified name) uses it as
  written.
- **(b) "Cannot be used"**: the call is ill-formed against the transformed
  entity: no viable function in it for the argument list (or no function
  at all, e.g. a variable or a type), or deduction / conversion fails
  there. Ambiguities and access errors count the same (the trial runs with
  `tf_none`). Nothing checks that the transformed entity preserves the
  outcome of overload resolution.
- **(c) Diagnostics** when every remaining candidate was discarded:
  "no matching function for call to 'f': the remaining candidates were
  discarded after their decorators transformed them", with a note per
  discarded specialization ("candidate 'T f(T) [with T = int]' discarded:
  its transformed form does not accept the arguments"). An error inside a
  transformation is reported where the decorator is written, also when the
  call that caused it is in an unevaluated or SFINAE context (it is not a
  substitution failure).
- **(d) Address-of and explicit instantiation**:
  `resolve_address_of_overloaded_function` (`class.cc`) and
  `do_decl_instantiation` (`pt.cc`) replace the specialization by the
  function of the **same type** in its transformed entity, and give "the
  transformed form of 'f<int>' has no function of type 'int(int)'"
  otherwise. Address-of resolution itself (which specialization matches the
  target type) uses the template as written. An explicit instantiation
  marks the transformed function used; it has internal linkage, so it is
  not an instantiation other translation units can use.
- **Variable templates**: `finish_template_variable` (`pt.cc`) returns the
  transformed variable for a decorated template's specialization; error
  "the transformed form of 'v<int>' is not a variable" otherwise.
- The transformed entities live in reserved namespaces with internal
  linkage: every translation unit makes its own.

### 3. Void decorators

- A decorator whose call `E(^^entity)` returns `void` (decided from the
  type of the call, built as in a template so nothing runs:
  `cp_metaclass_void_decorator_p`) replaces nothing. It runs on the real
  entity and acts through `queue_injection`.
- **Evaluation**: once, as an immediate invocation evaluated with
  `cxx_decorator_evaluation` set, which makes `cxx_eval_outermost_constant_expr`
  treat it like a consteval block (so `queue_injection` is allowed). The
  queue is then drained: `queue_injection(ts)` goes to the **global
  namespace** (user decision), `queue_injection(ns, ts)` to `ns`
  (`cp_inject_into_namespace`, from wherever the declaration is).
  `immediate_injection` is not supported in a void decorator.
  A void decorator must be `consteval` (a constexpr function's call is not
  evaluated as an immediate invocation).
- **When**: classes after the class is complete (at the end of the
  class-specifier; for a nested class its member function bodies are still
  waiting for the outermost class); functions, variables, aliases right
  after the declaration; class templates (`template <class T> @d struct
  Box`) after each instantiation is complete, once per specialization
  (`cp_decorated_class_instantiated`, at the end of
  `instantiate_class_template`); function and variable templates when a
  specialization is first used (selected by a call, named, its address
  taken), once per specialization, on the transformed entity or on the
  specialization itself.
  For class templates, when a specialization is completed is decided by
  "Instantiation order for void decorators" (below).
- **Stacking**: the replacing decorators run first (bottom-up), then the
  void ones on the final real entity, bottom-up among themselves. A void
  decorator written below a replacing one gets a warning (always on):
  "decorator 'd' returns 'void': it runs after the decorators that replace
  the declaration and should be written above them".
- With only void decorators the declaration is parsed where it is, as
  written (no prototype, no re-parse); the entity is what the declaration
  added to its scope (`cp_decorated_mark` / `cp_decorated_new_entity`: the
  scope's declaration chain before and after). A redeclaration that adds
  nothing to the scope is not found ("a decorator must be followed by a
  declaration").
- `std::formatter` / `std::hash` specializations are written in the
  injected tokens at global scope with qualified names
  (`template <> struct std::formatter<\(cls)> ...`), which is valid there
  (`exit-formattable.C`).

### Known limits

KNOWN_ISSUES 216-220.

### After the merge of the mainline round 2026-12-02 d

No code conflicts. Checked by `decorators/integration-round-d.C`:

- `token_refl_base` reads the pristine copy of an injected buffer, which
  `cp_materialize_injection` now takes after marking the token locations
  (`cp_expansion_location`). X1 tokens of code parsed from injected tokens
  therefore carry marked locations; injected again they are re-marked from
  the pure location, and `source_text_of` still gives the literal's text.
- `has_definition` asked by a replacing decorator sees the prototype as
  parsed in place (a written body counts); asked by a void decorator it
  sees the real function right after its declaration, and a member
  function defined in its class counts while its body waits for the end
  of the class.
- `decltype` of a macro call in a decorated declaration: the decorator
  re-emits the declaration as written, and the re-parse gives the same
  types as the prototype (declared type without parentheses, a reference
  with them).

## Design round on mainline (2026-12-02 e)

User decisions: `recon/milestones-r1.md`, sections from "组合测试发现的设计问题" on.

### 1. The part of a block that waits is template code

Before: when a statement of a function template has a macro call that
depends on a template parameter, the statement and the rest of its block
are saved as tokens and, at the instantiation, parsed as ordinary code
with the names of the template parameters bound to the arguments ("bind").
Consequences: both branches of `if constexpr` were checked, a
requires-expression that does not hold was a hard error, packs were not
there.

Now (`cp_late_parse_cache` mode 1 under `cp_in_deferred_block`, and the
functions `cp_region_*` in `pt.cc`):

- `cp_region_begin`: `push_inline_template_parms_recursive` puts the
  template parameters back in scope (`processing_template_decl` > 0); two
  block scopes are opened (a declaration in a block directly inside a
  template parameter scope would be taken for a parameter); every
  parameter and variable of the instantiation that is visible is bound, by
  name, to the declaration of the template it was instantiated from (found
  by reading `local_specializations` backwards), so `t` has type `T` again;
  function parameter packs of the template are bound from
  `DECL_ARGUMENTS` of the pattern.  A visible declaration that has no
  pattern is its own local specialization.
- the statements are parsed into a statement list of their own, as code of
  the template; `cp_region_args` holds the arguments meanwhile.
- `cp_region_end` leaves the scopes; `cp_region_tsubst` substitutes the
  statements at once into the block that is being instantiated.

`current_function_decl` stays the specialization (`at_function_scope_p`
compares it with `cfun`).  Two predicates make the template's declarations
behave: `cp_region_decl_p` (a declaration of the pattern bound by
`cp_region_begin`: not a variable of an enclosing function for
`outer_var_p`) and `cp_region_local_p` (a variable declared in the region:
dependent for `decl_dependent_p`, so `auto u = ...; u.v` does not ask for
the deduced type).

Macro calls in the region are not deferred again
(`cp_parser_statement_or_defer` does not probe when `cp_region_args` is
set).  Where the parser needs to know something that depends on a template
parameter, it substitutes the known arguments:

- `cp_region_known_expr (expr)`: `tsubst_expr` in an unevaluated context
  with `processing_template_decl` 0; variables declared in the region get a
  stand-in declaration with the substituted type (`auto` deduced from the
  substituted initializer) in a copy of the local specializations.
  `error_mark_node` if the expression names a pack or the substitution
  fails (tf_none).
- receiver form (`cp_parser_macro_call`): the friend macros are looked up
  in the class of the known object; the expansion is spliced where the
  call stands and parsed as template code, with the receiver tokens as
  written.
- expression macros (`cp_macro_expr_select`): the declaration is selected
  with the known object and arguments.
- operator form (`cp_region_probe_operator`, called at the six operator
  sites when the operator expression is type-dependent): the expression is
  substituted; `cp_operator_macro_instantiate` records the selected macro
  instead of expanding; if there is one, the expansion is spliced as in
  code outside of a template.  The statement re-parse after a mark
  (`cp_operator_mark_end`) goes through the same region parse.
- typename (`cp_parser_lookup_name`): a qualified name with a dependent
  scope is looked up in the known scope; if it is a type, the name is
  treated as if `typename` had been written.

When the known expression is `error_mark_node` (pack, or an error that only
counts if the code is instantiated), the call stays a `MACRO_EXPR_CALL`
placeholder that is expanded during the substitution, as an expression.  A
one-token receiver that names a pack is then kept as the parsed element
(`cp_macro_note_one_token`), so `(ts.getv!() + ...)` works.

DECISION (implementation): "expanded during that parse using the known
arguments" is implemented by substituting what the parser asks about, not
by parsing the region with the arguments bound: only so are discarded
branches not instantiated.  Calls on packs wait for the substitution
because the element is not known before.

### 2. Interpolation levels

`cp_parser_token_sequence` keeps a stack of the nested literals it is
copying.  After the backslash of an interpolator, each `^` counts one level
and each `^^` (one token) two (`cp_parser_token_interpolator_level`).  An
interpolator is evaluated when its level equals the nesting depth at that
point; with a lower level it belongs to an inner literal and is copied as
tokens; a higher level is an error ("belongs to the literal N levels
outward, but only M literals enclose the one it is in", with a note naming
the macro expansion the tokens came from).  `$name`/`${}` are level 0 of the
outermost literal only.  When an error occurs inside an interpolator with a
level, a note says that the tokens may have been put into a further
literal.

### 3. Macros at namespace scope, friends

- A static consteval member with the macro signature and an annotated
  member function are errors (`cp_parser_macro_call`: "is a member
  function: macros are declared at namespace scope"; the annotation
  handler in `tree.cc`: "is declared as a member").  A static member
  function can still be the implementation that `macro_expr(^^C::impl)`
  names.
- `cp_macro_friend_macros` collects, from `DECL_FRIENDLIST` of the class
  of the object and of its bases, the friends named like the call:
  annotated functions (expression macros) and consteval functions with
  the macro signature (raw-token macros).  `cp_macro_object_macros` is
  the first step of the receiver form.  With friend expression macros the
  object is the first argument and nothing else is looked up (no ADL).
- `obj.Class::name!()` means the friends of `Class`, which must be a base
  of the class of the object.  `Class::name!()` without a receiver finds
  nothing (a class has no macros of its own).
- A friend declaration does not make the name visible to the plain form;
  the macro is defined at namespace scope before the class (or the
  expression macro is a hidden friend and found through the receiver).

### 4. `= default`

`grokfield` (friends) and `cp_finish_decl` (namespace scope) accept
`= default` on a declaration with the `macro_expr` annotation: no body is
made, the declaration is marked with an internal attribute
(`macro_expr_set_defaulted`, appended at the end of the attributes).  A
missing `= default` is an error ("must be declared `= default`"), a body
too.  `grok_op_properties` allows non-member `operator=` and `operator[]`
with the annotation; `build_new_op` and `build_op_subscript` then also
look for non-member candidates when an expression macro can be selected.

### 5. Plain form

`cp_parser_macro_lookup_name`: ordinary lookup; if the result is not a
function (or only member functions), the namespaces enclosing the scope
are searched outward for functions of that name.  A function that is not
a macro still hides (error as before).

### 6. `macro_expansion_context()`

No change in the compiler: the context is `current_function_decl` when the
macro is evaluated, which is the template at the definition and the
specialization for everything that waits for the instantiation (the
dependent call and the rest of its block).  Test
expansion-context-deferral.C.

## Stable mangling of waiting macro calls (KNOWN_ISSUES 209)

A macro call that waits for the instantiation in a signature
(`template <class T> auto f(T t) -> decltype(t.getv!())`, or an expression
macro with dependent arguments) was mangled `u<n>__macro_call<N>E`, N being
its index in `late_macro_table`: one specialization got different symbols
in different translation units. Now the symbol depends only on the call
as written (`mangle.cc`, `write_expression`, case `MACRO_EXPR_CALL`):

    u 12__macro_call X <callee> E [<hash>] <arg>* E
    <callee> ::= dt <object> <name>       obj.m!(...)
             ::= pt <object> <name>       obj->m!(...)
             ::= <name>                   m!(...)
             ::= sr <scope> <name>        C::m!(...) (class scope)
             ::= sr <namespace>+ E <name> ns::m!(...)
    <name>   ::= <source-name> [<template-args>]
    <hash>   ::= Lj <token count> E Ly <FNV-1a 64> E <template-arg>*
    <arg>    ::= X <expression> E

- The receiver is the object expression, mangled as an expression: a
  function parameter is `fp_`, a template parameter `T_` (positional).
- The macro is named as written; a qualified name gets the scope of the
  first declaration that lookup found (`late_macro_entry::fns`).
- Unparsed tokens (the arguments of a raw-token macro of a type-dependent
  receiver; receiver tokens of a call without object expression, not
  observed) are hashed: FNV-1a 64 over their canonical spelling, each
  token as `print_token` spells it (factored out of `print_token_seq`), a
  single space between tokens (`cp_macro_mangle_tokens`, `parser.cc`).
  Number literals are spelled from their value, so `0x10` and `16` are
  the same. A token that holds an entity or a value (`CPP_PREPARSED_EXPR`,
  a token with `tree_check_p`: an interpolated reflection or constant from
  injected tokens) is byte 1 in the text and is written after the hash
  with its own encoding (`write_template_arg`: a type, `L_Z...E`, a
  literal; a parameter as `X fp_ E`); a namespace has no such encoding
  and is spelled into the text. Names in the tokens, template parameters
  included, are spelling: renaming a template parameter that the tokens
  name changes the symbol, as in any spelling-based scheme.
- Parsed arguments of an expression macro (operand 2) are expressions,
  positional like any dependent expression.
- Example: `f<A>` above is
  `_Z1fI1AEDTu12__macro_callXdtfp_4getvELj0ELy14695981039346656037EEET_`,
  which the demangler prints as
  `decltype ({parm#1}.getv!(0u, 14695981039346656037ull)) f<A>(A)`
  (`cp-demangle.c` prints a vendor expression named `__macro_call` as
  `<callee>!(<rest>)`; an unpatched c++filt prints
  `__macro_call({parm#1}.getv, 0u, ...)`).
- Equivalence: a redeclaration has its own call (its own table entry), so
  `cp_tree_equal` compares two `MACRO_EXPR_CALL`s by the same parts
  (`cp_macro_calls_equal_p`: name, scope, template arguments, `.`/`->`,
  the unparsed tokens with `token_seqs_equal_p`'s rules, object and
  arguments), and `iterative_hash_template_arg` hashes the name and the
  token hash (`cp_macro_call_hash`) instead of the table index. Before,
  the generic comparison compared the table indexes, so a declaration and
  its later definition did not have equivalent signatures.
- Tests: `macro-mangle.C` (symbols), `macro-mangle-two-tu.C` with
  `macro-mangle-two-tu-aux.cc` and `macro-mangle-two-tu.h` (one TU has
  more waiting calls before the shared declarations and calls
  specializations defined in the other; links and runs),
  `libiberty/testsuite/demangle-expected`.

## X2 round 3: member templates; decorators before the template-head

Branch `decorators-3` on `e1f442bb75c`, user decisions of 2026-12-02.
Tests: `decorators/exit-member-template.C`, `exit-template-whole.C`;
`neg-forms.C` and `neg-templates.C` updated (the cases that are now
supported).

### 1. Member function templates and static data member templates

`struct C { template <class T> @m T f(T) const; template <class T> @m
static constexpr T v = ...; };` (also in class templates): each
specialization is transformed, with the semantics of round 2 (overload
resolution and deduction with the template as written, discard and
re-resolve, caching, address-of, explicit instantiation, void decorators).

- **Registration**: `cp_decorated_register` accepts member templates of
  classes (not of local classes; not constructors, destructors or
  conversion functions).
- **Where the transformed members live**: they must be members of the
  class of the specialization (they use `this` and private members), and
  that class is complete. `cp_decorated_parse_class` reopens it, like
  GCC's lazily declared special member functions: `push_to_top_level`,
  the namespace, a block scope with the template parameter names bound
  (`cp_bind_template_parms`, M6), `push_nested_class`, `TYPE_BEING_DEFINED`
  set for the time of the parse, a parser of its own over the result as a
  member-specification, then the late passes (bodies, default arguments).
  `add_method` inserts into the sorted member vector of a complete class
  (`find_member_slot`); a static data member is entered there by hand.
- **Not in overload resolution**: every identifier equal to the template's
  name in the result is replaced by `__decorated_<mangled name of the
  specialization>` (plus `_<stage>` for intermediate stages) before the
  parse, so a later call `obj.f(x)` still sees only the template as
  written. The name is the same in every translation unit (the inline
  member functions are COMDAT). The transformed entity is found by that
  name (`cp_decorated_class_entity`).
- **Member calls** (`build_new_method_call`, `call.cc`): after `tourney`,
  a selected specialization of a decorated member function template is
  tried in its transformed form (the original object and arguments, the
  functions of the original baselink replaced); not accepted: discarded,
  `tourney` again; diagnostic as in round 2.
- Static data member templates: `finish_template_variable` already
  returns the transformed variable.

### 2. Decorators before the template-head (minimal)

`@m template <class T> struct Box { ... };`, also function, variable and
alias templates (and concepts), at namespace and class scope.

- The decorator runs once, at the definition. The prototype is the
  template itself, parsed in place in the reserved scope (as every other
  prototype); the decorator gets a reflection of that template
  (`is_template`, `identifier_of`); `declaration_tokens_of` returns the
  whole declaration as written, template-head included. The result
  replaces the declaration (it may declare a template, several things, or
  anything). `cp_metaclass_find_prototype` / `cp_decorated_new_entity`
  prefer a `TEMPLATE_DECL`.
- A void decorator before the template-head runs once after the
  definition, on the real template.
- Nothing more: no queries about template parameters, no per-
  specialization behaviour (that is the decorator after the template-head).

KNOWN_ISSUES 240-241.
## Lexical macro lookup mode (`-fmacro-lookup=lexical`)

User decision 2026-12-02 (`recon/milestones-r1.md`, "纯词法宏的编译选项";
paper section "An alternative: purely lexical macros").  Option
`-fmacro-lookup=[full|lexical]` (`flag_macro_lookup`, `c.opt`; 0 = full,
the default, 1 = lexical).  Default mode unchanged.  Tests:
`lexical-two-phase.C`, `lexical-template.C`, `lexical-friend.C`,
`lexical-expr-macro-neg.C`.

### What the option changes

- **Lookup** (`cp_parser_macro_call`): the step that collects the friend
  macros of the class of the object and of its bases
  (`cp_macro_object_macros`) is skipped.  `expr.name!(...)` and
  `expr.name!` find what `cp_parser_macro_lookup_name` finds for `name`
  (ordinary lookup, inner scopes hide outer ones, using-declarations
  count); `expr.ns::name!()` the macro of that namespace.  No
  argument-dependent lookup: a name that finds no raw-token macro is
  "macro %qE has not been declared" (also for the plain form, where full
  mode would try an expression macro found by ADL).
- **Expression macros and operator macros**: a `macro_expr` annotation is
  an error, "expression macros are not available with
  `-fmacro-lookup=lexical`" (`handle_annotation_attribute`, `tree.cc`; for
  a function template, whose annotation is not handled at the
  declaration, in `cp_finish_decl` where `= default` is accepted).  The
  selection of an expression macro is never entered
  (`expr_macro_p` stays false).
- **No deferral**: with the friend step gone nothing sets `defer_p`, so
  the receiver form never makes a `MACRO_EXPR_CALL` placeholder;
  `cp_parser_statement_or_defer` does not probe (no rest-of-block region);
  `cp_note_dependent_operator` records nothing (no operator marks, no
  statement re-parse at instantiation).  Every call is evaluated and
  spliced where it is written, also in a template with a type-dependent
  receiver, and the expansion is parsed as template code by the ordinary
  parser: dependent names wait for the instantiation, the rest is bound
  and checked at the definition, `typename`/`template` are needed where
  C++ needs them ("need 'typename' before ..." at the definition).
- **`obj.name!` fallback off**: the fallback of the bracketless form to a
  static data member `name` of the object's class that holds a token
  sequence depends on the type of the object, so it is not done; without a
  macro `name` the call is an error.
- **`macro_expansion_context()`**: no change in the compiler; since
  nothing waits, it is always the function where the call is written, the
  template in a template (`lexical-template.C`: `has_template_arguments`
  is false after a dependent call, and the display string has no "with").

### Decisions

- `t.decl!(k); return k;` with `decl` -> `int \(a) = \(r).v;` in a
  template **works** under lexical: the expansion is parsed at the
  definition as `int k = t.v;`, which declares `k` for the rest of the
  block.  The task description expected an error ("k not declared"); that
  is not what expanding at the definition gives, so the test checks that
  it works (`lexical-template.C`, `g`).  What lexical mode costs at the
  definition is shown instead by an expansion that needs `typename`
  (`lexical-two-phase.C`, `g2`) and by undeclared names in the expansion
  and after the call (diagnosed although the template is never
  instantiated).
- A macro declared after the template is not found (ordinary lookup at
  the definition): "macro %qE has not been declared" at the definition.
- The option does not imply `-fproc-macro`; without it nothing changes.

## Pack arguments of waiting expression-macro calls

User decision 2026-12-02: "after instantiation everything is a concrete
entity; use entities, not text".  Resolves KNOWN_ISSUES 223 (`cnt!(ts...)`
in a function template: "'ts' was not declared").  The same round added
operator macros in fold expressions and the comma and call operators as
operator macros (sections below).

### Element tokens

`cp_macro_element_token (expr, loc)` (`parser.cc`) makes one
`CPP_PREPARSED_EXPR` token that stands for an expression that exists only
as a tree: the parse cache's marker (`TREE_VEC`: tokens, expression,
`current_function_decl`, context key), with the expression set, so every
occurrence in the expansion uses it (the parse cache's "first occurrence
only" rule does not apply: the marker is in the macro's input, not made by
`cp_materialize_injection`), and with tokens that are one
`CPP_PREPARSED_EXPR` token holding the expression itself (what a lambda,
`sizeof` or `noexcept` in the expansion parses, where the context key
differs).  `cp_macro_element_tokens (argv, loc)` makes `E1 , E2 , ...`.

Consequences for the macro: such a sequence is ordinary tokens for size,
indexing, `subseq`, `split_commas` (each piece is one element) and
interpolation; `source_text_of` throws (a `CPP_PREPARSED_EXPR` has no
source text); `display_string_of` shows the element's tokens, i.e. the
expression (`ts#0,ts#1` for the instantiated pack parameters):
`print_token` prints a marker as its tokens (before it printed the
`TREE_VEC` with `dump_expr`; markers were never visible to a macro
before).  An element used several times is the same tree each time: an
operand with side effects is evaluated once per occurrence, like pasted
text (macro-expr-operator-fold.C, the `+=` impl uses each operand once).

### Expression-macro calls

Nothing changed at the definition: the arguments of a waiting call were
already parsed as template code (`ts...` is a pack expansion there) and
kept in operand 2 of the `MACRO_EXPR_CALL`; `tsubst_expr` already expanded
pack expansions among them for the selection.  What changed:

- `cp_macro_call_pack_args_p (t)`: an argument is a pack expansion, or the
  count differs from `late_macro_entry::arg_toks` (a partial instantiation
  expanded one already).
- `tsubst_expr`, `MACRO_EXPR_CALL`: with pack arguments the arguments and
  the object are substituted in an evaluated context (they are the
  arguments of the expansion now), otherwise unevaluated as before.
- `cp_macro_expr_instantiate`: with pack arguments, `args` is
  `cp_macro_element_tokens` of the substituted arguments, one element per
  argument, pack or not (`cnt!(1, ts..., 2)` is 1 element, N elements, 1
  element); nothing is noted for the parse cache.  Without packs nothing
  changed: the tokens as written, the cache from the substituted
  arguments, `source_text_of` works.
- A receiver whose object expression names a pack (`(ts).dbl!()` inside a
  fold or expansion) is one element token, for raw-token and expression
  macros (also the type-dependent receiver path, `raw_args_p`).  This
  replaces `cp_macro_note_one_token`, which kept a one-token receiver
  `ts` as the cached element and failed when the receiver was longer or
  the expansion used it twice.
- The expansion is parsed as before (`cp_late_parse_expression`, one
  expression).  In a deferred region the call is the placeholder that is
  expanded at the substitution (unchanged): the elements do not exist
  while the region is parsed.

### Operator macros whose operands name a pack (item 5 of the task)

`cp_operator_macro_instantiate`: if the operator expression of the
template names a pack (`(ts + V{1})...`, `(0 + ... + (ts + V{1}))`; the
expression is substituted once per element), the receiver and args are
element tokens of the substituted operands.  Before, a one-token operand
`ts` was not cached and was parsed again by name: "'ts' was not
declared", in and outside of deferred regions.  In a region this is the
placeholder path ("expanded as one expression at substitution"); that
stays: the element is not known while the region is parsed, so splicing
into the region's tokens is not possible.  The same holds for a raw-token
receiver macro on a pack in a region (`(ts).dbl!()`): the element token
fixes the name lookup, the "one expression" rule remains (a statement or
declaration expansion of such a call is still an error, KNOWN_ISSUES 221).

### Operator macros in fold expressions

User decision 2026-12-02.  `fold_expression` (`pt.cc`), which builds one
step `left @ right` while a fold is expanded at the instantiation, arms
`macro_expr_op_slot`; if the step selects an operator macro,
`cp_fold_operator_macro (fn, loc, left, right)` evaluates its impl with
receiver = an element token of the left operand and args = an element
token of the right one (an element of the pack, the init operand or the
result of the inner step) and parses the expansion as one expression
(`cp_late_parse_expression` without template parameter binding; the
names in the expansion are looked up in the instantiation).  The implicit
parentheses of a fold make that the same as splicing.  Steps whose
operator is not a macro are ordinary (`(W{5} + ... + ts)` with W + W
ordinary and W + V a macro).  Compound assignment folds (`(acc += ... +=
ts)`) and comma folds go through the same path.  An empty unary fold is
what C++ says (only `&&`, `||`, `,`).  Test macro-expr-operator-fold.C
(right, left, binary folds, grouping shown with a non-commutative macro,
mixed, `+=`, one element, in a deferred region).

### Comma operator macros

`cp_parser_expression`: the comma loop arms the slot around
`build_x_compound_expr`; a selected macro gets receiver = the tokens from
the start of the expression to the comma (`a , b` for the second comma of
`a , b , c`), args = the right operand, and the expansion is spliced over
`[start, end of right operand)`; the loop then starts again at the first
token of the expansion.  Only this loop: the commas of argument lists,
template arguments, initializer lists, declarations and the comma before
`...` of a fold are not operators.  In templates: `cp_note_dependent_
operator` and the region probe as for the other operators, and
`tsubst_expr` `COMPOUND_EXPR` arms the slot for noted expressions.

### Call operator macros

- `grok_op_properties`: `operator()` may be a non-member (friend or
  namespace scope) when it is an operator macro declaration (as
  `operator=` and `operator[]` already could).
- `build_op_call` (`call.cc`): when the slot is armed, the non-member
  `operator()` found by ordinary lookup and ADL on (object, args...) are
  candidates next to the class's member `operator()` and the surrogate
  calls; a selected annotated declaration is handed back through the
  slot; a selected ordinary member is an ordinary call.
- `cp_parser_postfix_expression`, `(`: the slot is armed when the callee
  is an expression (not a name or overload set) of class type or
  type-dependent; a selected macro gets receiver = the tokens of the
  postfix expression so far (the callee), args = the tokens between the
  parentheses, and the expansion replaces `[callee start, ')']`
  (`cp_splice_restart_at`, as for the subscript).  Dependent calls are
  noted and the region probe asked, as for the other operators; at the
  instantiation `tsubst_expr` `CALL_EXPR` arms the slot around
  `finish_call_expr` for noted calls; if an argument was a pack
  expansion, args are element tokens of the substituted arguments.  In a
  function body that path is rarely reached: the operator mark makes the
  statement a region at the instantiation, the region probe selects the
  macro with the known arguments, and the expansion is spliced with the
  argument tokens as written (`a...`; KNOWN_ISSUES 248).  A callee that
  names a pack (`(fs(1) + ...)`) fails the probe and is expanded at the
  substitution with element tokens.
- The call form `f!(...)` is unchanged; `->` and `->*` stay unsupported.

### Annotation of an abbreviated function template

(The macro annotation is gone since 2026-12-04; the `tsubst_attribute`
fix below stays for annotations in general.)

`[[=std::meta::macro_expr(^^impl)]] decltype(auto) cnt(auto&&...) =
default;` (the example of the task) gave an ICE when it was selected:
the annotation is evaluated before the declaration becomes a template
(the `auto` parameters make it one), so its value is a `TARGET_EXPR`, and
`tsubst_attribute` substituted it.  `tsubst_attribute` now keeps an
annotation whose value is a `TARGET_EXPR` as it is.

### Tests

- `macro-expr-pack-args.C` (run): the example (3), empty pack, mixed pack
  and non-pack arguments, a fold built by the macro from `split_commas`
  pieces each used twice, pattern `(ts * 2)...`, selection by element
  types, `source_text_of` throws / `display_string_of` shows `ts#0`,
  receiver pack used twice, a deferred region, operator macro operands
  naming a pack outside and inside a region, raw-token receiver pack in
  a region.
- `macro-expr-operator-fold.C` (run), `macro-expr-operator-comma-call.C`
  (run: comma outside and inside templates, declarators/arguments/
  initializers untouched, comma folds both ways, `int` commas ordinary,
  call operator with one and two arguments, on a prvalue, ordinary
  member and macro overloads in one class, in templates, with a pack
  expansion as arguments).
- `macro-expr-dependent.C` re-blessed: `a4(1, 2, 3)` is 3 (was the "'ts'
  was not declared" error).
- `macro-expr-operator-forms.C` re-blessed: the friend `operator()(const
  C&, int)` macro is valid and `c(1)` is 11 (were "must be a member
  function" and "no match for call").

## Instantiation order for void decorators

**Since the branch `annotate` this rule is behind
`-fdecorator-eager-instantiation` (default off)**; the default is
"annotate and query-driven completion" below. Namespace injection from a
per-instantiation decorator no longer depends on the flag (allowed in both
modes since 2026-12-04, see "Per-instantiation decorators may inject
outside their class").

Branch `void-decorator-order` on `eb3eedac585`, user decision of
2026-12-02 (a concrete form of the "partial order over the instantiations
of a program" that P2996R13 §4.4.8 mentions and does not adopt). Tests:
`decorators/void-order.C`, `void-order-pointer.C`, `void-order-self.C`,
`void-order-lazy.C`, `void-order-error.C`, `void-order-tu.C` (+
`void-order-tu2.cc`, `void-order-tu.h`); `exit-void-order.C` changed.

Problem: `std::hash<Box<long>>{}(Box<long>{1})` named `std::hash<Box<long>>`
first (naming `Box<long>` as a template argument does not instantiate it,
[temp.inst]/2), the primary was used, then `Box<long>{1}` instantiated
`Box<long>` and its void decorator injected `template <> struct
std::hash<Box<long>>`: "specialization after instantiation" in one
translation unit, a silent ODR violation across two (one that never
completes `Box<long>` uses the primary).

### The rule

X is a specialization of a class template with a void decorator after the
template-head (per-instantiation; registered in
`decorated_class_templates`, the most general template, also when the
decorator is on a partial specialization). The type is judged after
substitution and alias expansion.

100085. **X named as a type itself** is completed there: the type of a
   declaration or of a type-id after the declarator, cv-qualifiers and
   array bounds removed, and the return type of a declared function
   (`Box<long> x;`, `extern Box<long> e;`, `using B = Box<long>;`,
   `void f(Box<long>);`, `Box<long> g();`, `static_cast<Box<long>>`).
   Hook: `grokdeclarator` right after the declarator loop (every
   declaration and, through `groktypename`, every type-id).
   `Box<long>* p;`, `void f(Box<long>&);`, `static_cast<Box<long>*>(q)` do
   **not** complete it.
100086. **Any specialization formed whose template arguments mention X in any
   form** completes X first: X, cv X, X*, X&, X&&, arrays, pointers to
   member, function types (return and parameters), nested in the template
   arguments of class specializations (`pair<Box<long>*, int>`), packs.
   For class templates, variable templates and function templates,
   including deduced function template specializations
   (`take(b)` with `b` a `Box<char>*` forms `take<Box<char>*>`).
   Hooks: `lookup_template_class` right after `coerce_template_parms` and
   before the specialization table is searched (so the explicit
   specialization the decorator injected is the one found), and
   `instantiate_template` before `retrieve_specialization` (an injected
   `template <> int tag<Box<long>>()` or `template <> constexpr int
   seen<Box<long>>` is found). Inner mentions are completed first. This
   covers substituted arguments too (`std::hash<Box<T>>` in a function
   template, the default argument `hash<_Value>` of
   `std::unordered_set<Box<long>>`, which is formed during the set's
   coercion).
100087. **Self-reference**: X that is being instantiated or defined
   (`TYPE_BEING_DEFINED`: `std::vector<Node<T>>`,
   `std::unique_ptr<Node<T>>`, `std::vector<Node<T>*>` members of
   `Node<T>`) is skipped; its decorators run once at the end of its own
   instantiation.
100088. **Errors**: completing X is an ordinary implicit instantiation; if it is
   ill-formed there (`std::hash<Box<S>>` with `S` incomplete), that is a
   hard error, also during deduction (SFINAE does not apply to it).
100089. **Language rule, not checked (ill-formed, no diagnostic required)**: if
   instantiating X changes the meaning of entities whose uses do not
   mention X (a decorator of `Box<T>` that injects
   `std::hash<Pair<T>>`) and the program depends on that change, it is
   ill-formed NDR: a translation unit that uses `std::hash<Pair<long>>`
   without mentioning `Box<long>` sees the primary. GCC's same-TU
   "specialization of ... after instantiation" error stays as it is.

Only translation units with a decorated class template pay anything
(`decorated_class_templates` is null otherwise); class templates without
void decorators keep lazy instantiation (`Z<char>* p;`, `W<Z<char>>` with
an ill-formed `Z<char>` body still compile).

`cp_decorated_complete_type` (rule 1), `cp_decorated_complete_args` /
`cp_decorated_complete_mentioned` (rule 2), `cp_decorated_complete_class`
(the check and `complete_type`), all in parser.cc next to
`cp_decorated_class_instantiated`.

Observing it in tests: `std::meta::is_complete_type` instantiates in this
GCC (also for templates without decorators), and an unqualified call with
an `X*` argument completes X through argument-dependent lookup (ordinary
GCC behaviour); `void-order-pointer.C` uses `(marked)(...)` against an
injected `marked(X*)` overload instead.

### Known limits

KNOWN_ISSUES 251-255.

## Token sequences and macro state in modules

Before: any `TOKEN_SEQ` reaching a CMI (a `^^{...}` literal in an
exported function body, a default member initializer, a constexpr
variable) was "sorry, unimplemented: token sequences in modules"; and with
`-fproc-macro` the CMI carried `MACRO_EXPR_CALL` nodes whose operand 0
indexes `late_macro_table`, a table private to the translation unit, so an
importer that instantiated such a template indexed a table that does not
exist there (ICE in `cp_operator_mark_p`). Now both are streamed with the
trees that refer to them (`module.cc`, `trees_out::core_vals` /
`trees_in::core_vals`; helpers in `parser.cc`). Test:
`g++.dg/modules/tokseq-1_a.C`, `tokseq-1_b.C`.

### Token sequences

- `TOKEN_SEQ`: the token count, then per token one number (kind, keyword,
  flags and the five bits of `cp_token`), the location, and the value
  through the tree streamer: identifiers, literals, the `TREE_VEC` of a
  parse-cache element, the reflection or constant of an entity or value
  token (`CPP_PREPARSED_EXPR`), `void_node` of a placeholder. A token with
  `tree_check_p` writes its value and qualifying scope; its deferred access
  checks are dropped. The reader gives the node a vector of its own (no
  shared store).
- `REFLECT_EXPR`: the kind (`REFLECT_EXPR_KIND`, in
  `base.u.bits.address_space`) was not streamed at all, so every reflection
  came back as `REFLECT_UNDEF`; it is now written after the operand. This
  also keeps the kind of parameter, variable and other reflections, which
  were lost before.
- Locations: the module location machinery (`state->write_location`), as
  for expressions. Tokens keep their locations in the importer, so a
  diagnostic in an expansion points into the module's source ("In module
  m, imported at u.cpp:2: ... m.cppm:6:14: error: expected
  primary-expression").

### Macro state of templates (streamed, option 1 of the task)

All state a template body needs at instantiation that is not in its trees
is in two tables:

- `late_macro_table` (waiting macro calls, rest-of-block regions, operator
  marks; reached through operand 0 of `MACRO_EXPR_CALL`). Writing a
  `MACRO_EXPR_CALL` writes the entry as a `TREE_VEC`
  (`cp_late_macro_entry_tree`: name, lookup result, receiver and argument
  tokens as `TOKEN_SEQ`s, argument token list, template parameters,
  explicit template arguments, flags, the `;` token, function parameters
  in scope, qualifying class). A mark's token range in the pristine buffer
  (`op_start`, `op_close`) becomes its tokens. The tree is made once per
  entry (`late_macro_entry_trees`), so the dependency walk and the
  streaming see the same node. The reader makes a new entry
  (`cp_late_macro_entry_from_tree`) and puts its index in operand 0.
- `late_operator_sites` (type-dependent operator expressions of templates:
  token ranges of the operands, keyed by the expression). An expression
  that is a site has a bit in `tree_node_bools` (one bit per expression in
  every CMI) and, after its operands, a `TREE_VEC` of the two operands'
  tokens and the template parameters (`cp_operator_site_tree`). The reader
  records it in `late_operator_saved` (`cp_set_operator_site_tree`), which
  `cp_dependent_operator_site_p`, `cp_dependent_operator_copy` and
  `cp_operator_macro_instantiate` consult when the expression is not in
  `late_operator_sites`. Without sites an importer would never select an
  operator macro inside an imported template (selection is only attempted
  at sites), so streaming the marks alone would not be enough.
- The operand tokens of all sites are taken at the end of the parse of a
  module interface (`cp_save_operator_sites` in `c_parse_file`), while the
  main token buffer is still alive: a range that crosses into an expansion
  dereferences tokens of that buffer.
- In an importer everything behaves as in the defining translation unit:
  waiting calls expand at instantiation; a mark re-parses the rest of the
  block when an operator macro is selected (`twice_inc(W{5})` is
  `5 + 1 * 2 + 10`, not `(5 + 1) * 2 + 10`), also for an operator macro
  declared only in the importer; positions without a mark (default member
  initializers) replace the whole expression, as in one translation unit.
- Bug fixed on the way: the `parms` of a site (`current_template_parms`)
  was not seen by the GC (the site map is a plain `hash_map`); the list can
  be replaced (synthesized template parameters) and collected. It is now
  kept in `late_operator_exprs` with the expression. Writing a CMI with
  libstdc++ headers in the global module fragment hit it.

### Cost

One bit per expression node in every CMI, plus the tokens of every
type-dependent operator expression of the module's templates, global
module fragment included, when the interface is compiled with
`-fproc-macro`: `cppsyn.gcm` 4.90 MB before, 6.21 MB now (4.81 MB without
`-fproc-macro`).

### Not covered

Other translation-unit-private tables are not streamed (KNOWN_ISSUES
256-258): token reflections of imported declarations (X1 `token_refl_*`),
decorated templates and `class(metafn)` tables (X2), lazily parsed bodies
of member functions injected into template specializations (M6
`lazy_injected_bodies`). Header units were not tried.

## Interpolation of classes convertible to info

Branch `interp-info` on `eb3eedac585`, user decision of 2026-12-02. Tests:
`token-injection/interp-info.C`, `interp-info-other.C` (and the older
`interp-convertible.C`).

In `\(x)`, `\^(x)`, `\^^(x)` (and `$x`, `${x}`, the elements of a pack
interpolation): when the type of `x` is a class type implicitly
convertible to `std::meta::info`, such as a metalib-style typed handle with
`consteval operator std::meta::info() const`, `x` is converted first and
the result is an entity token, exactly as if
`\(static_cast<std::meta::info>(x))` had been written.

Order (`std::meta::__interp` in `<meta>`; the compiler only builds the
call, so a dependent operand is decided at the instantiation):

100090. convertible to `token_sequence` (a sequence, `list_builder`, a class
   with `operator token_sequence`): its tokens, as before;
100091. `info` itself, or implicitly convertible to `info`: converted, then an
   entity token (or the tokens, if the value is a token sequence). This
   comes before the value-token cases, so a class that is also structural
   or string-like (`size()`/`data()`) is converted to info ("info wins");
100092. `token`, `operators`, `punctuator`: as before;
100093. a class with a non-explicit conversion function (not a template) to
   `info` (or a reference to it) in the class or a base, whose conversion
   nevertheless fails (several conversion functions: ambiguous;
   inaccessible): the conversion is still done, so the usual error is
   reported ("conversion from 'AB' to 'std::meta::info' is ambiguous",
   with "required from here" at the interpolation). Found by reflection
   (`__has_info_conversion`: `members_of`/`bases_of`, unchecked access);
100094. otherwise as before (value token, string token, or "cannot become a
   token"): a class convertible to `int` only or to `info` only through an
   `explicit` conversion function is unchanged.

`__interp` now takes its operand as a forwarding reference (it was
`const _Tp&`), so a conversion function that is not `const` works on a
non-const lvalue, as `static_cast` does. The type cases compare
`remove_cvref_t<_Tp>`.

Note for `<meta>` code: `^^info` reflects the alias `std::meta::info`;
`dealias` of a return type that is `info` is not equal to it, compare with
`dealias(^^info)`.

### Known limits

KNOWN_ISSUES 260-261.

## Structured native interface

User design of 2026-12-02 (paper, "A structured interface"). Branch
`native-structured`, cut from the mainline `eb3eedac585`. The text
interface of X4 (`std::meta::native_result fn(const char*)`) is unchanged
and keeps working; this adds a second interface through which bound
elements cross the boundary in both directions and native code can ask
reflection questions.

    // token_injection_native.h, plain C
    extern "C" tin_result make_accessors (const tin_api *api, tin_seq args,
                                          tin_seq *result);
    struct Shape { geo::Inner in; float w;
      consteval { std::meta::queue_injection (
        std::meta::native_call (^^make_accessors, ^^{ \(^^Shape) })); } };

### What exists

- `contrib/token-injection/include/token_injection_native.h` (C99 and C++,
  only `<stdint.h>`): handle types `tin_handle` = `uint32_t`, `tin_seq`,
  `tin_token`, `tin_info` (typedefs of it; 0 is never valid); `tin_result
  { bool ok; const char *text; }` (layout of `std::meta::native_result`);
  `TIN_TOKEN_*` (the values of `std::meta::token_kind`); `tin_api`, a table
  of C function pointers whose first members are `uint32_t version`
  (`TIN_API_VERSION`, 1) and `uint32_t size` (`sizeof (tin_api)` of the
  compiler); new members are only appended. Functions, version 1:
  - token level: `seq_size`, `seq_at` (a new token handle), `token_kind`,
    `token_spelling` (NULL for a bound element), `token_entity` (the
    reflection behind an entity token, 0 otherwise), `token_value_text`
    (integer and floating constants of value tokens, `expr_as_string`);
  - reflections, with the names and semantics of `std::meta`:
    `identifier_of`, `display_string_of`, `has_identifier`, `is_type`,
    `is_class_type`, `is_namespace`, `is_function`, `is_variable`,
    `is_nonstatic_data_member`, `is_class_member`, `type_of`, `parent_of`,
    `dealias`, `members_of`, `nonstatic_data_members_of` (access unchecked;
    they return the count and fill `min(count, cap)` entries of a caller
    array, `UINT32_MAX` after a failure);
  - building: `seq_new`, `seq_append_text` (lexed like `tokenize`, no
    preprocessing), `seq_append_entity` (an entity token for a reflection
    handle), `seq_append_seq`, `seq_append_token` (tokens as they are,
    bound elements stay bound elements);
  - `last_error`: the message of the last failed call.
- The native function returns `{ true, NULL }` after storing the handle of
  its result in `*result` (0: the empty sequence), or `{ false, message }`
  (thrown as `std::meta::exception`, as for the text interface).
- `contrib/token-injection/include/token_injection_native.hpp` (C++17, on
  the C header only): see "C++ layer" below.
- Example: `contrib/token-injection/example/structured.cpp` with
  `make_accessors` (the C table directly) and `describe_fields` (the typed
  C++ layer), two error-path functions, `main.cpp` uses both, `errors.cpp`
  and three new CTests.

### Selection of the interface (decision)

By the declared signature of `fn`, which the compiler sees. No second
`native_call` function: `native_signature (fn)` in `parser.cc` gives 1 for
`R fn(const char*)` and 2 for `R fn(const tin_api*, U, U*)` where `R` is
`std::meta::native_result` or a class `tin_result` of the global namespace
(either for either interface), `tin_api` a class of the global namespace,
`U` a 32-bit unsigned integer type and the first pointer to const.
Anything else is the error "does not have the signature
'std::meta::native_result(const char*)' or 'tin_result(const tin_api*,
tin_seq, tin_seq*)'". The check is by name, like the existing one for
`native_result`; the user's translation unit includes the same C header as
the library (the example's `macros.h` does).

- `<meta>`: `native_call` calls `source_text_of(__args)` only if
  `__builtin_token_query(7, __fn)` (new: "is a structured native
  function") is 0. For the structured interface the argument may be any
  sequence: interpolations, concatenations, `tokenize` results.
- The builtin (`__builtin_token_seq (10, …)`) decides again from the
  declaration; for the text interface it still refuses a sequence that is
  not one piece of source text.

### How a call works (`native_call` in `parser.cc`)

- Lookup, loading and the signature/symbol errors are shared with the text
  interface (`native_function_of`, `native_signature`, then the loop over
  the libraries).
- `native_session`: `entries` (handle H is `entries[H-1]`: kind `'s'`
  with a `vec<cp_token, va_gc>*`, `'t'` with a copy of the `cp_token`,
  `'i'` with a `REFLECT_EXPR`), `strings` (every string handed out,
  `xstrdup`ed, freed after the call), `last_error`, and `invalid` (the
  first invalid handle). `native_cur` points to the running session (saved
  and restored, although a native function cannot start another call).
- The arguments are a copy of the argument vector (handle 1), so appending
  to it does not change the caller's sequence. A token handle is a copy of
  the token, so it stays valid when its sequence grows.
- The table is one `static const tin_api` of `static` functions in
  `parser.cc`; the header is included from `contrib/` by a relative path
  (`#include "../../contrib/token-injection/include/token_injection_native.h"`),
  so the compiler and libraries use one definition.
- Invalid handles: `native_get` checks range and kind, records "seq_at:
  12345 is not a valid token sequence handle" and returns NULL, the API
  function returns 0/NULL; after the native function returns, the compiler
  reports "'native_call': 'fn' used an invalid handle: …" at the call and
  the call is not a constant. A result handle that is not a sequence is
  the error "returned N, which is not a valid token sequence handle".
- Reflection queries: `native_reflect_query (loc, ctx, op, r, &err)` in
  `reflect.cc` (declared in `cp-tree.h`). It calls the `eval_*` functions
  of the metafunctions but never throws: the precondition that would throw
  (`has_identifier`, `has_type`, `has_parent`, complete class) is checked
  first and the std::meta message is returned in `err`, which the API
  stores as `last_error` ("type_of: reflection does not have a type"). A
  `std::meta::exception` object made during the evaluation would have to
  be thrown somewhere; none is made. `members_of` uses
  `access_context::unchecked()` (a constructor of two null reflections),
  `ctx` is the evaluation that runs `native_call` (for `class_members_of`).
  Function-body and class-definition reflections (X1) are nothing to these
  queries, as for the metafunctions. `identifier_of_name` and
  `display_string_text` were split out of `eval_identifier_of` and
  `eval_display_string_of` for this.
- Result: the tokens of the result entry become the result sequence as
  they are. Entity tokens made by `seq_append_entity` are
  `CPP_PREPARSED_EXPR` holding the `REFLECT_EXPR` at the location of the
  call, i.e. what `\(r)` makes; injecting them gets the M3 meaning (a type
  becomes a `CPP_DECLTYPE` token, a member `[: r :]`, …). Entity tokens of
  the argument passed through `seq_append_token`/`seq_append_seq` are the
  original tokens.
- One evaluation is one call, speculative evaluations do not call
  (unchanged, `cxx_constexpr_begin_native_call`).

### Bug fixed on the way: member order of a class being defined

`class_members_of` returned the members of a class that is still being
defined (P4380R1 2.4, `TYPE_BEING_DEFINED`) in reverse order of
declaration: `finish_member_declaration` prepends every member but the
`TYPE_DECL`s, and `unreverse_member_declarations` fixes the order only
when the class is complete. The example's `describe_fields`, called in a
consteval block of the class, listed `weight` before `id`. Now the leading
non-`TYPE_DECL` part of `TYPE_FIELDS` is reversed when the class is being
defined; this applies to `std::meta::members_of` and
`nonstatic_data_members_of` too.

### Bug fixed on the way: long lines in lexed text

`lex_text_into_tokens` (used by `tokenize`, the text interface's result
and `seq_append_text`) crashed with "internal compiler error: in
linemap_add" for a line of a few hundred characters (the first probe of
the structured API, a 400-character string literal, and equally
`tokenize` of such a string). The C++ front end has read the whole main
file before any constant evaluation, so the line table is at depth 0; a
long line in the pushed buffer makes the lexer start a new map
(`linemap_line_start` -> `linemap_add (LC_RENAME)`), and `linemap_add`
asserts that a rename does not happen at depth 0. The locations of these
tokens are replaced by the location of the call anyway, so
`lex_text_into_tokens` raises `line_table->depth` to 1 while it lexes
and restores it afterwards. Test: `tokenize-long-line.C`.

### C++ layer (`token_injection_native.hpp`)

- (a) `tin::info`, `tin::token` (`kind()`, `spelling()` and `value_text()`
  as optionals, `entity()`), `tin::token_sequence` (default constructor =
  `seq_new`, `size`, `[]`, range-for, `+= "text"` lexed, `+= info` entity
  token, `+= seq`, `+= token`); free functions with the std::meta names
  (`identifier_of`, `display_string_of`, `has_identifier`, `is_type`,
  `is_class_type`, …, `type_of`, `parent_of`, `dealias`, `members_of`,
  `nonstatic_data_members_of` returning `std::vector<info>`). A failed
  query throws `tin::exception` with `last_error`.
- `tin::run<Required = TIN_API_VERSION>(api, args, result, f)`: checks
  `api->version >= Required` ("the native library needs version 99 of the
  structured interface; the compiler provides 1"), makes `api` current
  (a `thread_local`, so the free functions need no API argument, like
  std::meta), calls `f(token_sequence) -> token_sequence`, stores the
  result, and turns any exception into `{ false, what() }`.
- (b) `tin::typed`, in the style of metalib: `handle` (any reflection) with
  `try_into<K>()` returning `result<K>` (value or message, `unwrap()`
  throws) and `into<K>()`; `kind<Abilities...>` derives from `handle` and
  from each ability as a CRTP base `template <class Self> struct A`, which
  contributes member functions and optionally a requirement
  (`static bool check(info)` and the text for the message); a kind
  converts implicitly to any kind with a subset of its abilities;
  `K::holds`, `K::try_from`, `typed::try_make<K>(info)`. Abilities:
  `displayable`, `identifiable` (`try_get_identifier`), `parented`
  (`try_get_parent` -> `handle`), `typed_entity` (`get_type` -> `type`),
  `type_entity`, `class_record` (`get_members<K>()`, `get_data_members()`),
  `class_member` (`get_class`), `nonstatic_data`, `function_entity`,
  `namespace_entity`. Kinds: `type`, `class_type`, `data_member`,
  `member_function`, `namespace_`. A failed narrowing says
  "reflection 'int' is not a class type". Kinds named in ability bodies
  are made dependent on `Self` (`D<K>`), because the kinds are complete
  only after the abilities are defined.
- Differences from metalib: runtime C++17 instead of consteval with
  `std::meta::info`; abilities are CRTP templates (no deducing this); the
  ability set is not canonicalized (two orders are two types, convertible
  both ways); no `==`; five kinds only.

### Example output

`make_accessors` for `struct Shape { geo::Inner in; float w; }` (printed
with `display_string_of` of the returned sequence; `^^geo::Inner` and
`^^float` are entity tokens, not text):

    ^^geo::Inner const& get_in() const { return in; }void set_in(^^geo::Inner const& v) { in = v; }^^float const& get_w() const { return w; }void set_w(^^float const& v) { w = v; }

Injected into `Shape`, where `Inner` is not visible by its name, the
accessors compile and work (`s.set_in (geo::Inner {8}); s.get_in ().a`).

### Tests

- `g++.dg/token-injection/native-call-structured.C`: selection (structured
  signatures with either linkage and `std::meta::native_result` as return
  type accepted, with interpolated, concatenated and `tokenize`d
  arguments), seven wrong signatures, the source-text rule still applying
  to them, `tin_result` for the text interface, layout checks of the C
  header. The existing `native-call-*.C` pass unchanged (the signature
  message only gained " or '…'").
- Positive path and error paths needing a library: CTest of the example
  (`app` with a self-check of its output, `structured_not_class`,
  `structured_version`, `structured_bad_handle`, and `missing_file` of the
  text interface).
- The C header compiles as C99 (`gcc -std=c99 -pedantic -Wall`).
- Windows: no `_WIN32`-specific code was added; the call goes through the
  real function pointer type as before. Not compiled for Windows in this
  round.

### Version 2 of the table (user decisions of 2026-12-02)

`TIN_API_VERSION` is 2; the members of version 1 stay where they were and
these are appended (a library checks `api->version >= 2` before using
them; `tin::run` requires version 1 by default and the version-2
wrappers check for 2).

- **`invoke (name, args, nargs, out)`**: any function of `std::meta` by
  name. `tin_value` is `{ uint32_t kind; uint32_t handle; union { int64_t
  i; uint64_t u; double d; const char *s; } v; }` (16 bytes) with kinds
  `INFO`, `INT`, `UINT`, `DOUBLE`, `BOOL`, `STRING`, `ARRAY` (a handle of
  the new array kind) and `ACCESS` (`TIN_ACCESS_UNCHECKED`,
  `_UNPRIVILEGED`, `_CURRENT`). `native_invoke` in `parser.cc`:
  - converts the arguments to trees (a `REFLECT_EXPR`; `long long` /
    `unsigned long long` / `double` constants; a string literal of type
    `const char[N]`, which converts to `string_view` and is a range of
    `char`; an array as a compound literal `info[N]`, a range of `info`;
    an access context as a `TARGET_EXPR` of the `CONSTRUCTOR` that
    `native_access_context` in `reflect.cc` builds);
  - looks up `std::meta::NAME` and builds the call with
    `finish_call_expr (..., tf_none)` (overload resolution, deduction,
    conversions as in source), with `in_consteval_if_p` set so that the
    immediate invocation is not folded while it is built and
    `processing_template_decl` cleared; if no overload matches, once more
    with `access_context::unchecked ()` appended (so `members_of (r)` is
    the unchecked one; an explicit access argument is used as given);
  - evaluates it with `cxx_eval_native_invoke` (`constexpr.cc`): a quiet
    copy of the evaluation context of `native_call`, under a
    `CLEANUP_POINT_EXPR` so that temporaries (vectors) are destroyed. A
    thrown `std::meta::exception` gives its `what ()` as `last_error`
    ("invoke: std::meta::template_of: reflection does not have template
    arguments"); the exception object is then destroyed and freed as
    `__cxa_end_catch` does (its strings are on the constexpr heap: without
    the destructor the outer evaluation failed with "allocated storage has
    not been deallocated");
  - converts the result: `info` -> INFO, `bool` -> BOOL, integers and
    enumerations -> INT/UINT, floating -> DOUBLE; `basic_string_view` and
    `vector` results are wrapped in `reflect_constant_string` /
    `reflect_constant_array` first, so the value is a template parameter
    object (static: nothing on the constexpr heap outlives the call) whose
    `DECL_INITIAL` (a `STRING_CST`, or a `CONSTRUCTOR` of reflections) is
    read; any other result type is a failure naming the type.
- **`current ()`**: the access context of the function that contains the
  call of `std::meta::native_call` (`cxx_native_call_caller` walks the
  constexpr `call_stack` to the call of `native_call` and takes the callee
  of the entry before it), with the consteval-block lambda replaced by its
  scope as `reflect_current_scope` does; outside a function the current
  class or namespace. In `v2.cpp` (a consteval block at namespace scope)
  `nonstatic_data_members_of` of a class with one private member gives 2
  (unchecked), 1 (unprivileged), 1 (current).
- **Unique reflection handles**: every reflection handle is made by
  `native_add_info`, which looks for an equal reflection among the entries
  with the same `native_reflection_hash` (kind, and canonical type, decl
  UID or tree code; chained through `native_entry::next_info`) and
  compares with `compare_reflections`, the function behind `==` on
  `std::meta::info`. So within a call `type_of (m) == type_of (m)` and two
  `members_of` give identical arrays. Token and sequence handles are not
  shared.
- **Arrays**: entry kind `'a'` with a `vec<tree>` of reflections;
  `array_new`, `array_append`, `array_size`, `array_at`.
- **Diagnostics at a token**: `error_at`, `warning_at`, `note_at` take a
  token handle and report at the token's location (a token of the
  argument keeps where it was written; a token without a location, such as
  an entity token, at the call). After an `error_at` the call fails like a
  returned `{ false, message of the first error }` (unless the function
  returned its own failure); several may be reported first.
- **`depend_on_file (path)`**: `deps_add_dep (cpp_get_deps (parse_in),
  path)`: the file is listed in the `-M`/`-MD`/`-MMD` output like an
  included file (nothing without dependency output). The example's
  `read_text` reads `shader.glsl` with it, which replaces the
  `OBJECT_DEPENDS` of `main.cpp`; CTest `depfile` compiles `main.cpp` with
  `-MD -MF` and finds the file (Ninja folds the build's own `.d` files into
  `.ninja_deps`).
- C++ layer: `tin::invoke<R>(name, args...)` (R: `info`, `bool`, an
  integer type, `double`, `std::string_view`, `std::vector<info>`;
  arguments of those types, strings and `tin::access`), wrappers on it
  (`is_public`, `is_protected`, `is_private`, `is_static_member`,
  `is_virtual`, `is_pure_virtual`, `is_const`, `is_enum_type`,
  `is_union_type`, `is_template`, `is_enumerator`,
  `has_template_arguments`, `has_default_member_initializer`,
  `template_of`, `template_arguments_of`, `bases_of`, `members_of (r,
  access)`, `static_data_members_of`, `enumerators_of`, `parameters_of`,
  `return_type_of`, `substitute`, `size_of`, `alignment_of`); `info ==`;
  `tin::error_at/warning_at/note_at (token, msg)`; `tin::token_error`,
  which `tin::run` reports with `error_at` at its token before failing;
  `tin::depend_on_file`; typed layer: `handle ==`, ability `accessible`
  on `data_member` and `member_function`.
- Tests: CTests `structured_v2` (`v2.cpp`: invoke of is_public,
  is_private, size_of, template_arguments_of, enumerators_of, bases_of,
  has_default_member_initializer, template_of + substitute round trip, an
  exception message, unique handles, the three access contexts),
  `structured_diagnostics` (warning at 19:65, error at 19:71, note at
  19:76 of `errors.cpp`), `structured_token_error`, `depfile_compile` +
  `depfile`; dg: the layout of `tin_value` and the version in
  `native-call-structured.C`.

- **`invoke ("lookup", "ns::T")`** (coordinator, for code shared between
  compile time and native code, where `^^ns::T` cannot be written):
  `native_lookup` splits the name at `::` and calls
  `lookup_qualified_name` component by component from the global
  namespace (every component but the last must be a namespace or a class,
  completed first); a `TYPE_DECL` gives its type (an alias stays an
  alias), a single function its `FUNCTION_DECL`, a function template its
  `OVERLOAD`, as `^^` does; `get_reflection` makes the reflection. "::"
  alone is the global namespace. Not found, ambiguous (`TREE_LIST`) or an
  overload set: 0 and last_error ("invoke: lookup: geo2::nope: 'nope' not
  found"). The handle is the one an entity token of the same entity gets
  (dedup), so `lookup ("geo2::P") == entity of \(^^geo2::P)` in v2.cpp.
- **Small struct results**: `std::meta::member_offset` (offset_of) is
  returned as INT, the total number of bits (`bytes * CHAR_BIT + bits`,
  read from the evaluated `CONSTRUCTOR`); `std::source_location`
  (source_location_of) as STRING "file:line:column" (`file_name ()`,
  `line ()`, `column ()` called on the result and evaluated). C++ layer:
  `tin::lookup`, `tin::offset_of` (bits), `tin::source_location_of`.
  Checked in v2.cpp (`offset_of` of `P::c` is 32, the location of `C` is
  `v2.cpp:8:`).

### Bug found on the way: `releasing_vec` of a `vec_safe_copy`

The first `invoke` crashed in `build_new_op` (`quick_push`, call.cc) while
substituting `reflect_constant_array`: `native_meta_call` passed
`releasing_vec a (vec_safe_copy (args))` to `finish_call_expr`; the
destructor of a `releasing_vec` gives its vector to the cache of
`make_tree_vector`, whose users `quick_push` a few elements without
reserving, and the copy had room for exactly its elements. The arguments
are now pushed into a vector from the cache.

### Version 3: call by reflection (`invoke_info`, `std::meta::invoke`)

User design of 2026-12-02. Branch `invoke-info`, cut from the mainline
`64d610990d8`. The by-name `invoke` reached only `std::meta` functions and
could not give explicit template arguments (`extract<int>`). Version 3
calls a function given as a reflection, natively and at compile time.

    // token_injection_native.h, appended to tin_api (TIN_API_VERSION 3)
    int32_t (*invoke_info) (tin_info fn, const tin_value *args,
                            uint32_t nargs, tin_value *out);
    // <meta>
    template<class R, class... Args> consteval R invoke(info fn, Args&&...);
    template<class... Args> consteval info invoke_reflect(info fn, Args&&...);
    // token_injection_native.hpp
    template<class R, class... A> R tin::invoke(info fn, const A&...);
    info tin::substitute(info templ, std::initializer_list<info>);
    template<class T> info tin::reflect_constant(T);   // arithmetic T
    template<class T> T tin::extract(info);            // arithmetic, bool,
                                                       // string_view, string
    template<class T> info tin::reflect_type();        // ^^T, arithmetic T

#### The callee

- `fn` reflects a function (any constexpr or consteval function: a user's
  function found with `lookup` or passed in as an entity token, a static
  member function, a `std::meta` function), a function template (its
  template arguments deduced from the arguments as for a call) or a
  specialization. Explicit template arguments: `substitute (templ,
  {targs...})` first (it resolves a function template specialization),
  then invoke that: `invoke_info (substitute (^^std::meta::extract,
  {^^int}), r)`.
- Not supported (decision, as allowed by the brief): non-static member
  functions (implicit or explicit object), constructors, destructors:
  "'S::mem' is a non-static member function". A static member function
  works (it is called like a free function).
- `invoke_callee (r, &err)` (`reflect.cc`): a `REFLECT_UNDEF` reflection
  whose handle (baselink stripped) is a `FUNCTION_DECL` or an `OVERLOAD`
  (a bare function template `TEMPLATE_DECL`, as `members_of` gives it, is
  wrapped with `ovl_make`, as `splice` does); anything else is "'X' is
  not a function or function template". Names in messages are
  `invoke_name`: the qualified name of a function or template without
  its signature (`lang_decl_name (f, 1)`), the display string otherwise.

#### Arguments: reflections as values (`invoke_build_call`)

The arguments are trees (native: `native_arg_tree`, the v2 conversions;
compile time: the objects the forwarding references refer to). A
`REFLECT_EXPR` argument at position I is passed according to the
parameter types at I of all candidates (`invoke_param_class`):

- every candidate has a parameter of type `std::meta::info` there (after
  removing a reference and cv): the reflection;
- every candidate has a non-dependent parameter of another type there:
  the value it reflects, as `[: r :]` gives it (`invoke_reflected_value`:
  the handle of a value or object reflection, a variable or an
  enumerator, `mark_used` and `convert_from_reference`); a reflection of
  anything else is "argument 1: 'int' is not a reflection of a value,
  object, variable or enumerator";
- a dependent parameter type, a pack, the ellipsis, or candidates that
  disagree (decision): a value or object reflection (what
  `reflect_constant` / `reflect_object` give) is passed as the value,
  any other reflection (a type, a variable, a function, ...) as the
  reflection. So `invoke<int> (^^twice, reflect_constant (6))` is 12, and
  `members_of (^^C)` through the by-name invoke still gets the class.

Candidates with no parameter I are ignored (not viable). Then
`finish_call_expr (fns, args, tf_none)` with `in_consteval_if_p` set and
`processing_template_decl` cleared (as `native_meta_call` did); failure
is "no overload matches these arguments (deduction or conversion
failed)". The by-name invoke uses the same function with
`std::meta::NAME`; its v2 retry with `access_context::unchecked ()`
appended is kept (only there).

#### Native results (`native_invoke_result`, parser.cc)

In this order, by the type of the call:

| Result | `tin_value` |
|---|---|
| `void` | `NONE` (decision: the kind, not a null info; the call is made) |
| a reference (glvalue) | `INFO`: `reflect_object` of the referenced object (static storage duration, otherwise reflect_object's exception "reflect_object failed") |
| `info` | `INFO` |
| `bool` / signed / unsigned integer / floating | `BOOL` / `INT` / `UINT` / `DOUBLE` |
| an enumeration | by-name `invoke`: `INT`/`UINT` (v2 kept, decision); `invoke_info`: `INFO` (reflect_constant) |
| `std::meta::member_offset`, `std::source_location` | `INT` (bits), `STRING` "file:line:column" (v2) |
| pointer to (cv) char | `STRING`, the constant string it points to (a string literal or a template parameter object; `s` NULL for a null pointer), otherwise "the result does not point to a constant string" (new; what `extract<const char*>` of `reflect_constant_string` gives) |
| `basic_string_view`, `basic_string` | `STRING` (via `reflect_constant_string`; `std::string` is new) |
| `std::vector<info>` | `ARRAY` (vectors of other types are no longer read as an empty array) |
| any other structural type | `INFO`: `reflect_constant` of the value (`extract` gives it back) |
| any other type | failure "the result type 'std::vector<int>' is not a structural type: its value cannot be reflected (use invoke<R> to get it by value)" |

The two versions differ only in the enumeration row and the
`unchecked ()` retry: a v2 library sees the same results as before
except that `std::string` and class results that used to fail now give
`STRING` / `INFO`, and an `INFO` argument at a non-`info` parameter is
now its value (it used to fail).

The evaluation is the v2 one (`cxx_eval_native_invoke`: quiet, under a
`CLEANUP_POINT_EXPR`); failures: "the call is not a constant expression"
(a function that is not constexpr, or any other non-constant
evaluation), the `what ()` of a thrown `std::exception`
("invoke_info: lib::meta_thrower: no luck"), "the function threw an
exception" for other thrown types. Every message starts with
"invoke_info: NAME: ".

#### Compile time: `std::meta::invoke<R>` and `std::meta::invoke_reflect`

- Declared in `<meta>` without bodies, so `metafunction_p` holds and
  `process_metafunction` gets the call; the names `invoke` and
  `invoke_reflect` are dispatched to `eval_invoke` before the metafunction
  table (which has at most three fixed arguments).
- `eval_invoke`: argument 0 is the `info` (it need not be a constant
  expression where `invoke` is called: a consteval function parameter, a
  loop variable over `members_of`); each further argument is a forwarding
  reference: its evaluated address is dereferenced
  (`cp_build_fold_indirect_ref`), so the argument is the user's object
  itself, alive in the user's evaluation (any type, structural or not; an
  rvalue argument is passed as an xvalue with `move`); an `info` argument
  is evaluated to its `REFLECT_EXPR` so that the value rule applies. The
  call is built by `invoke_build_call` and returned to the evaluator,
  which evaluates it in the user's context (non-quiet): an exception the
  callee throws propagates out of `invoke` (catchable), a callee that is
  not constant is the usual "call to non-'constexpr' function" error.
- `invoke<R>`: the type of the call must be R after removing cv (a
  reference result: R is the referenced type and the value is copied);
  otherwise `std::meta::exception` "invoke: the result type is 'int', not
  'long int'" (decision: exact match, no conversions; R = void discards
  any result). Any result type, including non-structural ones
  (`std::string`); a class prvalue is constructed directly in the object
  that the user's `invoke` call initializes (the `TARGET_EXPR` of the
  built call is stripped; with the temporary, a short `std::string`
  pointed into the temporary and its destructor failed).
- `invoke_reflect` (the name: an overload `invoke(fn, args...)` next to
  `invoke<R>(fn, args...)` would be ambiguous, since an explicit R would
  be taken as the first element of `Args`): `invoke_result_reflection`
  (shared with the native "other structural type" row): void -> the null
  reflection after the call; a glvalue -> `reflect_object` (static
  storage duration, otherwise reflect_object's exception); a structural
  prvalue -> `reflect_constant`; any other type -> `std::meta::exception`
  "invoke_reflect: the result type 'std::string' is not a structural
  type: its value cannot be reflected (use invoke<R> to get it by
  value)".
- Errors that are not the callee's (not a function, no match, wrong R,
  not reflectable) throw `std::meta::exception` like other metafunctions
  (`throw_exception`), so they can be caught.
- No `invoke<fn>(args...)` form: with a constant `fn`, `[:fn:](args...)`
  does it.

#### Lookup of fundamental types, C++ layer

- `lookup` (by-name invoke "lookup") accepts the fundamental type names,
  one spelling each (`int`, `unsigned`/`unsigned int`, `long long`,
  `long double`, `char8_t`, `decltype(nullptr)`, ...;
  `native_fundamental_type`): native code needs `^^int` for
  `substitute (^^extract, {^^int})`. Other types are built from these
  with the type traits of `std::meta` through the by-name invoke
  (`add_pointer (add_const (lookup ("char")))`).
- `tin::invoke<R>(info, args...)` (R also `void`), `tin::substitute
  (templ, {a, b})`, `tin::reflect_type<T>()` (`lookup` of
  `fundamental_name<T>()`), `tin::reflect_constant<T>(v)` for arithmetic
  T (`reflect_constant<T>` called by reflection, so the value has exactly
  type T and `extract<T>` gives it back: the plain by-name
  `reflect_constant (42)` makes a `long long`), `tin::extract<T>(r)` for
  arithmetic T and bool (`invoke<T> (substitute (lookup
  ("std::meta::extract"), {reflect_type<T> ()}), r)`) and for
  `std::string_view` / `std::string` (`extract<const char*>`, the
  pointer-to-char row). The wrappers need version 3 (`api3`).

#### Tests

- `g++.dg/token-injection/meta-invoke.C`: fn as a consteval function
  parameter, a plain `for` over `members_of` calling the static member
  functions, deduction, `substitute` then invoke (`twice<long>`,
  `extract<int>`, `extract<bool>`), reflections as values (a value, a
  variable, a dependent parameter, an `info` parameter kept, mixed),
  results (enum, `const E`, a short and a long `std::string`, a
  reference, void, a discarded result), `invoke_reflect` (structural
  value, enum, class, reference -> reflect_object, void -> null,
  dependent value argument).
- `meta-invoke-neg.C`: the messages of: not a function (namespace,
  type), non-static member function, no match, deduction failure, a
  reflection that is not a value, wrong R (two), non-structural result
  for `invoke_reflect` (`std::string`, `std::vector<int>`), a reference to
  an automatic object; a callee's `int` exception caught around
  `invoke`, a callee's `std::meta::exception`; a non-constexpr callee and
  an uncaught invoke exception as errors.
- CTest `structured_v3` (`example/v3.cpp`, native function `v3_facts`):
  `tin::extract<int/bool/char/double/std::string>`, a `std::meta`
  function template by reflection, a user function passed as an entity
  token and found by `lookup` (same handle), a static member function,
  deduction (INT -> long long, DOUBLE), `substitute` then invoke, value
  arguments (value, variable, dependent, info kept), an enum and a class
  result as reflections (injected as entity tokens they are the values),
  a reference result (`is_object`, extract), `const char*` and
  `std::string` results, void -> NONE, and ten failure messages. The
  version check of `structured_version` now says "provides 3";
  `native-call-structured.C` checks version 3 and the offsets of `invoke`
  and `invoke_info`.

### Version 3: wire types (class values across the boundary)

User design of 2026-12-02, same branch and version bump as call by
reflection. A value of a class type crosses the native boundary as a list
of values, without any assumption about its layout.

#### Convention

A wire type `T` has

    constexpr std::tuple<E...> to_wire() const;
    static constexpr T from_wire(E...);            // or a template
    static constexpr unsigned long long wire_check;   // 0: unchecked

where each `E` is a wire element: bool, an integer, a floating type, an
enumeration, `std::meta::info` (natively `tin::info`), `std::string` /
`std::string_view`, `std::vector` of a wire element, or a wire type. The
compiler recognizes a wire type by the three member names
(`native_wire_type_p`, `lookup_member`); `<meta>` by the concept
`__wire_type` (to_wire and wire_check).

#### Interface (`token_injection_native.h`, appended after `invoke_info`)

- `TIN_VALUE_LIST = 9`, `tin_list`; `list_new`, `list_append` (copies the
  value; a string at once), `list_size`, `list_at` (the style of the
  arrays of version 2; a list may hold any kinds, nested lists included).
  Session entry kind `'l'` with a `vec<tin_value, va_gc>`.
- A wire value is a list: the check value (UINT), then one value per
  element: BOOL, INT (signed integers and enumerations), UINT, DOUBLE,
  INFO, STRING, LIST (a vector, a nested wire type).
- Where wire values cross: a LIST argument of `invoke` / `invoke_info` for
  a parameter of a wire type (the class type that the parameter has in
  every candidate, `invoke_param_type`; otherwise "argument 1: a list
  needs a parameter of a wire type (with to_wire, from_wire and
  wire_check)"); a result of a wire type is a LIST (before every other
  row of the result table); `token_value (t, out)` reads a value token
  (scalars, and the token `\(v)` makes for a wire value); `seq_append_value
  (s, type, v)` appends a value token of the type `type` (a reflection:
  the native side names the type, e.g. `lookup ("ns::S")`) made from a
  LIST (wire type) or a scalar (arithmetic or enumeration type).

#### The encoding in the compiler (`<meta>`)

`std::meta::__wire_encode (const T&) -> info` and `__wire_decode<T> (info)
-> T` are consteval library code; the compiler calls them
(`native_wire_call`) and converts between their encoding and `tin_value`s
(`native_wire_read`, `native_wire_build`, parser.cc). The encoding of a
value is a reflection:

| Element | Encoding |
|---|---|
| a list (wire value, vector) | `reflect_constant_array` of the encoded elements (a template parameter object of type `const info[N]`, which reflects as a variable); an empty vector is the null reflection (no array of 0 elements) |
| bool / signed integer, enumeration / unsigned / floating | `reflect_constant` of the value as `bool` / `long long` / `unsigned long long` / `double` |
| info | `reflect_constant` of the reflection (a value of type info) |
| string | `reflect_constant_string` |

So the compiler only reads and builds reflections: values from
`REFLECT_EXPR_HANDLE`, arrays from the `DECL_INITIAL` of the template
parameter object (`native_array_elements` fills elements a `CONSTRUCTOR`
leaves out or gives as a range), strings from its `STRING_CST`; building
uses `reflect_constant_of_value`, and `reflect_constant_string` /
`reflect_constant_array` (of an `info[N]` compound literal) evaluated
with `native_eval`. `__wire_decode` checks, in this order: a list, the
number of elements (the check value and N members), the check value
(unless either side's is 0), each element's kind; failures throw
`std::meta::exception`:

    wire: geo3::skew: check value 9025937542101042737 does not match 15430975211982290706 (the members differ)
    wire: geo3::few: 3 elements expected (the check value and 2 members), 2 received
    wire: geo3::kinded: element 1: a signed integer expected, a string received

`to_wire` / `from_wire` run in the constant evaluator (an encoding
evaluated with `native_eval` inside `native_call`'s evaluation: transient
`std::string`s and vectors are fine).

- Native -> compiler through `invoke`: the argument is the unevaluated
  call `__wire_decode<T> (encoding)`, evaluated as part of the call; a
  mismatch is a failure of the invoke ("invoke_info: geo3::take_few:
  wire: geo3::few: ...").
- Compiler -> native: `__wire_encode (result)` evaluated, then read.
- `\(v)` of a wire type (in any token sequence, in particular the
  argument of `native_call`): `__interp` in `<meta>` encodes the value
  (the operand is a reference to the user's object, so non-structural
  members are fine) and calls `__builtin_token_seq (14, ^^T, encoding)`,
  which makes one value token (`CPP_PREPARSED_EXPR`) holding the
  unevaluated call `__wire_decode<T> (encoding)`. Injected, it is a prvalue
  of T (`consteval shape f () { return \(s); }`); `token_value` finds the
  encoding in the call (`native_wire_token_encoding`). A class value token
  could not carry a value with `std::string` members otherwise (it holds a
  constant).
- `seq_append_value` decodes at once (a mismatch fails there, e.g.
  "seq_append_value: wire: geo3::skew: check value ..."); the token is the
  decode call as above. For an arithmetic type the token is the converted
  constant (`build_static_cast`).

#### Native side (`token_injection_native.hpp`, C++17)

`tin::is_wire<T>`; `detail::wire_encode` / `wire_decode` (the same checks
and messages, with `T::wire_name` if present, otherwise "a wire type":
"wire: few: 2 elements expected (the check value and 1 members), 3
received"); `invoke` arguments of a wire type are encoded
(`arg_holder::make`), `invoke<T>` / `from_value<T>` decode;
`tin::value_of<T> (token)`; `tin::append_value (seq, type, v)`.

#### The shared header (`token_injection_wire.hpp`) and generation

- Dual mode, by the convention of the support header: with
  `TOKEN_INJECTION_RUNTIME` defined it includes the C++ layer and
  `tin::wire::info` is `tin::info`; otherwise `<meta>` and
  `std::meta::info`.
- `TIN_WIRE (T, m1, m2, ...)` (up to 16 members, after them in the class)
  writes `wire_tuple` (`std::tuple<decltype (m1), ...>`), `wire_name`
  (`#T`), `wire_check`, `to_wire` (a tuple of copies) and a variadic
  `from_wire` (aggregate initialization), in both modes; `constexpr` is
  dropped in native code compiled as C++17 (`TIN_WIRE_CONSTEXPR`;
  `std::string` is not a literal type there).
- The check value (decision): `tin::wire::check<wire_tuple> ("m1, m2")`,
  a constexpr C++17 FNV-1a hash of each member's name and the kind of its
  type (`b`, `i`/`u` and the size, `f` and the size, `e` and the size,
  `r` for info, `s` for strings, `v` and the element kind, `w` and the
  nested type's check value), never 0. It needs no reflection, so both
  sides compute the same number from the same header; what it detects is
  a different member name, order, count or element kind (not e.g. a
  change between two class types with the same check value).
- Automatic generation (decision: in the contrib header, not `<meta>`):
  `tin::wire::make_wire (^^T)`, compile time only, a consteval function
  returning the tokens of exactly what `TIN_WIRE (T, all members in
  declaration order)` writes (types as entity tokens, members as
  `this->\(m)`; the pieces with unbalanced brackets via `tokenize`); use
  it as `consteval { std::meta::queue_injection (tin::wire::make_wire
  (^^T)); }` inside the class. Native code cannot run it, so a type
  shared with native code through a header is written with `TIN_WIRE`
  (the simplest thing that works end to end: the same macro expands to
  the same code on both sides). Since the check values are equal, a type
  declared with `make_wire` at compile time interoperates with the same
  type declared with `TIN_WIRE` natively (tested:
  `generated::wire_check == written::wire_check`).

#### Tests

- CTest `structured_wire` (`example/wire.hpp` shared, `wire_native.cpp`
  in the library with `TOKEN_INJECTION_RUNTIME`, `wire.cpp`): a
  `geo3::shape` with string, int, info, vector<int>, a nested wire type,
  a vector of it, double, bool and unsigned members: compile time ->
  native through `\(s)` in the argument of `native_call` and `value_of`;
  native -> compile time -> native through `invoke<shape>` of a consteval
  function by reflection (argument and result); an empty string, vector
  and a void type round trip; native -> compile time through
  `append_value` (a value token in the result, injected into a consteval
  function). Errors, both directions: check value (another member name
  on the native side), count (unchecked, one member fewer), kind
  (unchecked, a string for an int), a mismatch in `append_value`, a list
  for a parameter of another wire type (decoded as that type: count
  error), a list for an `int` parameter.
- `g++.dg/token-injection/wire-compile-time.C`: compile-time round trip
  (all element kinds, empty vectors), `make_wire` gives the check value
  of `TIN_WIRE`, other member name / type change the check value, the
  three mismatch messages, one side unchecked, `\(v)` injected.
- `native-call-structured.C`: `TIN_VALUE_LIST == 9` and the offset of the
  last member.

### Compile-time diagnostics: `std::meta::error_at`, `warning_at`, `note_at`

User decision of 2026-12-02. In `<meta>`:

    consteval void error_at(token_sequence t, string_view msg);
    consteval void warning_at(token_sequence t, string_view msg);
    consteval void note_at(token_sequence t, string_view msg);
    // and the same for std::meta::token

- The diagnostic is at the location of the first token of `t`: tokens of
  `^^{ }` and of macro arguments keep their source locations, so a macro
  can point at one of its arguments (`pick_first!(1, bad, worse)` gives
  "34: second argument rejected" and "39: third argument rejected too" in
  `meta-error-at.C`). An empty sequence, or a first token without a
  location, gives the location of the evaluation (the user's call); a
  token made by `tokenize` carries the location of its `tokenize` call.
- `__builtin_token_seq (11, seq, kind, msg)` (the variadic token builtin;
  `__builtin_token_query` has a fixed prototype), returning an empty
  sequence. It is emitted only when `cxx_constexpr_begin_native_call`
  allows it (the outermost evaluation is manifestly constant-evaluated; a
  speculative fold is made non-constant instead, and evaluated again for
  real): checked with an immediate invocation in an ordinary function,
  which GCC folds several times, and the error appears once per
  compilation.
- `error_at` is an ordinary error: the program is ill-formed, the
  evaluation continues (the macro's result is still used). `warning_at`
  is `-Wmeta-diagnostics` (on by default; `-Wno-`, `-Werror=` and
  `#pragma GCC diagnostic` apply, at the location of the token).
  `note_at` is `inform`.
- `token_injection_diagnostic (loc, kind, msg)` in `parser.cc` is shared
  with the native `error_at`/`warning_at`/`note_at`.
- Test: `g++.dg/token-injection/meta-error-at.C`.

### Compile-time accessors for bound elements

Decision of 2026-12-02 (for metalib's dual mode), mirroring
`token_entity` / `token_value_text` of the native interface. In `<meta>`:

    consteval bool is_entity_token(token);  // \(r): a reflection
    consteval bool is_value_token(token);   // \(42), \(2.5), \(E::a), a class value
    consteval info entity_of(token);        // the reflection; throws otherwise
    consteval info constant_of(token);      // reflect_constant of the value; throws otherwise

- The predicates are `__builtin_token_query (9 / 10, t)`: the token is a
  `CPP_PREPARSED_EXPR` whose value is a `REFLECT_EXPR` (entity) or an
  `INTEGER_CST`, `REAL_CST` or `CONSTRUCTOR` (value). A parse-cache element
  (value a `TREE_VEC`) and string values (ordinary string literal tokens)
  are neither.
- `entity_of` is `__builtin_token_seq (12, t)`: the `REFLECT_EXPR` stored
  in the token, so `entity_of (s[0]) == ^^int` for `\(^^int)`.
- `constant_of` is `__builtin_token_seq (13, t)`:
  `reflect_constant_of_value` in `reflect.cc` does what
  `eval_reflect_constant` does with the constant's own (cv-unqualified)
  type (`convert_reflect_constant_arg`, then a value or object
  reflection), so `extract<int> (constant_of (t)) == 42` and
  `type_of (constant_of (t)) == ^^int`.
- Both throw `std::meta::exception` (from `<meta>`, after the predicate)
  for any other token.
- Test: `g++.dg/token-injection/token-bound-elements.C`.

## Fixes from combination test round 2

Branch `combo2-fixes` on `eb3eedac585`. Reproducers in
`/opt/p3294/scratch/combo2/`. Tests: `token-injection/deferred-region-constructs.C`,
`macro-function-body-of.C`, `splice-interpolated-constant.C`,
`receiver-type-id.C`, `receiver-type-id-lexical.C`;
`decorators/static-member-inline.C`, `operator-templates.C`,
`ctor-member-bodies.C`, `neg-friend.C`, `diag-reserved-names.C`.

### 1. Deferred regions (rest-of-block deferral parsed as template code)

The declarations of a region have the specialization as their context
(`current_function_decl` stays the specialization), which several places of
the template machinery did not expect.

- **Structured bindings** (ICE): `cp_region_end` popped the scopes of the
  region without reversing their names, so `DECL_CHAIN` of the base
  variable did not lead to the names (`tsubst_decomp_names`: "only 0 names
  provided", then a segfault). The region scopes are now popped with
  `reverse` = 1, as `do_poplevel` does.
- **Implicit captures of region variables**: `cp_region_local_p` compared
  `DECL_CONTEXT` with `current_function_decl`, which inside a lambda body is
  the `operator()`, so `u` was not dependent there and `mark_used` asked for
  its deduced type. The function of the region is now kept in
  `cp_region_fn` (set by `cp_region_begin`, restored by
  `cp_late_parse_cache`). The known-argument probe (`cp_region_known_r`)
  maps a normal capture proxy to the stand-in of the captured variable (an
  operator in `[=] { return u.v + 1; }` was an ICE in
  `register_local_specialization`); an init-capture makes the probe give up
  (`error_mark_node`, as for a pack).
- **Labels**: the region parse defined its labels in the function's label
  table and the substitution defined them again ("duplicate label", "jump
  to label skips initialization"). The table is swapped out for the parse
  (`cp_function_chain->x_named_labels`), so only the substitution defines
  the labels.
- **Local typedefs** (`using U = decltype(u); U x{};`): `tsubst` of a
  typedef type treated a function-scope typedef whose function is not a
  template as non-template code and returned the dependent type. A local
  specialization of the typedef is now used whenever there is one.
- **Local classes** (`Local::f(u)`): the `typename` probe of a qualified
  name with a dependent scope substituted the scope with the known
  arguments, which instantiated the local class and declared it in the
  region scope next to the pattern ("conflicting declaration"). A local
  class is looked into as it is.

### 2. Decorators

- **Inline static data member** (ICE in `varpool_node::get`): the neutered
  prototype stayed `DECL_NOT_REALLY_EXTERN` on `pending_statics`, so
  `c_parse_final_cleanups` reset `DECL_EXTERNAL` and then asked the varpool
  about a variable that is neither static nor external.
  `cp_metaclass_neuter_variable` clears the flag.
- **Operator templates**: `build_new_op`, `build_op_call` and
  `build_op_subscript` now treat a selected specialization of a decorated
  operator function template like `build_new_function_call` does
  (`decorated_operator_call`, `call.cc`): its transformed form is called
  with the operands (a member: `build_new_method_call` on a baselink of the
  transformed functions, the first operand as object); if that does not
  accept them the candidate is discarded and `tourney` runs again. In a
  template a non-dependent operator expression that used a transformed
  form keeps no overload (`*overload = NULL_TREE`), so it is resolved again
  at the instantiation. A rewritten candidate (reversed `==`, `<=>`) is not
  transformed.
- **Member operator templates**: `cp_decorated_parse_class` renamed only
  identifiers equal to the template's name; an operator-function-id
  (`operator` and up to three tokens whose spelling, `cpp_type2name` or the
  keyword, gives the name: `operator()`, `operator[]`, `operator new[]`)
  is now replaced by the reserved name too.
- **Constructors**: `cp_parser_decorated_declaration` recognizes a
  member-declaration that declares a constructor (decl-specifiers
  `explicit` [with its condition], `constexpr`, `consteval`, `inline`, then
  the class name and `(`) and parses the prototype in a reserved class
  named like the class, whose constructor it then is. Diagnostics hide such
  a class (a nested class with the name of the enclosing class cannot be
  written).
- **Bodies of member prototypes are not parsed**: after the reserved class
  of a member prototype is finished, its functions are taken off the
  queue of member function bodies. They named members of the real class,
  which are not members of the reserved class ("invalid use of non-static
  data member", "class has no field named"); every decorated member
  function with a body that used a member was affected. The decorators run
  before the bodies of the class are parsed anyway (KNOWN_ISSUES 204).
- **Friends**: "decorators on friend declarations are not implemented
  yet", and the declaration is parsed without its decorators. A hidden
  friend prototype would be declared in the enclosing namespace, where the
  result declares the same function again.

### 3. `function_body_of` of a function defined by a macro expansion

A function defined by a namespace-scope macro call `m!()` ends where the
expansion ends: the token after its body is the token after the call,
reached through the jump at the end of the expansion buffer, so the range
was not in one buffer and was not recorded. `token_refl_end` (used by
`cp_parser_note_tokens`) takes the end of the buffer instead when the
buffer ends with a jump that leads to that token.

### 4. Diagnostics

- `error.cc`: `dump_scope` skips reserved prototype scopes
  (`reserved_prototype_scope_p`: the namespace
  `__details_metafunction_generated` and its numbered namespaces, classes
  `__details_metafunction_generated_N`, the constructor class above); an
  alias declared in such a scope (the binding of a template parameter of a
  transformed specialization) is printed as its name, `'T' {aka 'struct
  A'}`; `dump_function_name` prints a transformed member
  `__decorated_<mangled>` as the specialization it was made for
  (`cp_decorated_spec_of_name`, a map filled by `cp_decorated_transform`).
- The discard note says when the transformed form is an expression macro
  ("its transformed form is an expression macro, which a function call does
  not select", with a note on the macro): `decorated_discard_inform`.
- An injected buffer records the macro whose expansion it holds
  (`macro_fn`, from `cp_macro_last_fn` set by `cp_macro_evaluate`) and
  whether it holds the final result of decorators (`decorator`). After "in
  expansion of macro M", if M was declared by such a buffer, the context
  says "macro M was declared by the result of the decorators here" at the
  decorator (`next_token_injection_site` returns that site).

### 5. Minor

- *(Superseded 2026-12-04: see "Interpolation takes no plain values; interpolated reflections parse as a splice".)* In injected tokens, `[: \(r) :]` where `r` reflects a value that is
  itself a reflection (`reflect_constant(c)`) puts the value `c` in the
  splice: the same as `[: \(c) :]` (`cp_materialize_injection`).
- The receiver form as a type-id (`using X = obj.type_of!();`): at the
  start of a type-specifier-seq, `name . name !` or `name -> name !` is
  handed to `cp_parser_receiver_macro_in_place` (kind -1, which now also
  passes the slot for a dependent call, so a dependent receiver in a
  function template defers the statement). Both lookup modes.

KNOWN_ISSUES 204, 216, 226 updated; 275-280.

## annotate and query-driven completion

Branch `annotate` on `02d5e0f7b14` (integration-3), user decisions of
2026-12-02; replaces the eager instantiation order as the default. Tests:
`decorators/annotate-hash.C` (+ `annotate-hash.h`), `annotate-hash-tu.C`
(+ `annotate-hash-tu2.cc`), `annotate-basic.C`, `annotate-neg.C`,
`annotate-inject-neg.C`, `annotate-template-id.C`,
`exit-void-order-annotate.C`; the `void-order*.C` tests and
`exit-void-order.C` now pass `-fdecorator-eager-instantiation`.

The design: a customization keyed on a decorated class (`std::hash`,
`std::formatter`) is **one generic constrained partial specialization**,
written once (in a support library), that checks an annotation and
forwards to an ADL function; the per-instantiation decorator only changes
its own class (annotates it, adds hidden friends):

```cpp
struct hash_tag {};
consteval bool has_annotation(info r, info t) { return !annotations_of_with_type(r, t).empty(); }
namespace detail { template <class T> std::size_t adl_hash(const T& x) { return hash(x); } }
template <class T> requires (has_annotation(^^T, ^^hash_tag))
struct std::hash<T> { std::size_t operator()(const T& x) const { return detail::adl_hash(x); } };
consteval void hashable(info cls) {
  annotate(cls, reflect_constant(hash_tag{}));
  queue_injection(cls, ^^{ friend std::size_t hash(const \(cls)& b) { ... } });
}
template <class T> @hashable struct Box { T v; int w; };
```

Nothing depends on the order of instantiation: whoever asks first
(`std::hash<Box<long>>` before `Box<long>`, `std::unordered_set<Box<short>>`
declared first, another translation unit) selects the partial
specialization through the constraint, whose `annotations_of` completes
`Box<long>` first.

### 1. `std::meta::annotate (info entity, info value)`

`<meta>` wrapper of `__builtin_annotate` (`CP_BUILT_IN_ANNOTATE`,
`cxx_eval_annotate` in constexpr.cc, `cp_annotate_entity` in reflect.cc).

- Adds an annotation as if `[[=v]]` had been written on the declaration of
  the entity: a class or enumeration (an alias annotates the class), a
  variable, a function, a namespace, an enumerator, a non-static data
  member. `value` is a reflection of a value or an object
  (`reflect_constant`); it is checked and evaluated like the operand of
  `[[=v]]` (structural, copy constructible), on a dummy declaration,
  because GCC ignores attributes added to a complete type.
- **Where**: wherever `queue_injection` is allowed, i.e. an evaluation that
  may have effects (a consteval block, a decorator, a macro); **any
  entity**, not only the decorated one or one in the block's scope (user
  decision). Not in a speculative evaluation (`mce_unknown`: not constant,
  nothing added). Elsewhere: "'annotate' not evaluated from 'consteval'
  block, decorator or macro".
- **Visible to every query evaluated after it**, later in the translation
  unit and later in the same evaluation; the evaluation is marked
  state-dependent (not cached). `annotations_of` lists it after the
  annotations the entity already has. (GCC keeps the attribute chain in
  reverse and `annotations_of` lists it from the end: the new attribute is
  put in front of the chain; every variant of a class that shared the old
  chain gets the new one.)
- **Equal annotations are not added again**: same type and the same value
  (`cp_tree_equal` of the evaluated constants), whether written in the
  source (`[[=hash_tag{}]] struct S`) or added before (every instantiation,
  a decorator and a consteval block). Different values of one type are
  separate annotations.

### 2. Query-driven completion

`annotations_of` / `annotations_of_with_type` already complete a class type
before reading its attributes (upstream `eval_annotations_of`), so asking
about a specialization of a class template with a per-instantiation void
decorator instantiates it and its decorators run (at the end of
`instantiate_class_template`) before the attributes are read. `members_of`
and the other queries that need a complete class complete it too. No
change was needed; tests: `annotations_of(^^Box<char>)` with `Box<char>`
never used before, `members<Box<char>>` in `exit-void-order-annotate.C`.

### 3. A per-instantiation decorator changes only its own class

- `queue_injection (cls, seq)` with a class reflection is the way a void
  decorator injects into its own class (plain class or per instantiation
  of a class template): the class must be the decorated one; the queue is
  drained in `cp_metaclass_run_void` and parsed by `cp_inject_into_class`
  (the complete class reopened like `cp_decorated_parse_class`, the
  declarator obstack saved). Only friend declarations can be added (they
  do not change the layout); a friend function defined there is a hidden
  friend (`DECL_FRIENDLIST`), found by ADL; its body is parsed right away.
  Anything that adds a member: "only friend declarations can be added to a
  complete class". The class is not the default target: plain
  `queue_injection (seq)` keeps its target (global namespace).
- `queue_injection (cls, seq)` outside a decorator of that class (another
  class's decorator, a consteval block): "'queue_injection' into the class
  'C' is allowed only from a decorator of that class".
- A void decorator that runs **per instantiation of a class template** may
  inject into a namespace (default target or `queue_injection (ns, seq)`).
  This was "a decorator that runs per instantiation may only change its own
  class; use a partial specialization and 'std::meta::annotate'" unless
  `-fdecorator-eager-instantiation`; removed 2026-12-04 (see
  "Per-instantiation decorators may inject outside their class").

### 4. `-fdecorator-eager-instantiation`

Gates the three hooks of "Instantiation order for void decorators"
(`grokdeclarator`, `lookup_template_class`, `instantiate_template`) and
nothing else (it used to also allow namespace injection from
per-instantiation decorators; that is allowed without it since
2026-12-04). Default off.
`exit-void-order.C` uses it (and so keeps `members<Box<char>> == "v w"`);
`exit-void-order-annotate.C` is the same Box test without it, written with
`annotate` and a constrained partial specialization of `members<T>`. The
mainline expectation before the eager rule (`members<Box<char>>` is ""
because `Box<char>` is never instantiated) holds in neither mode: with the
flag the template argument completes `Box<char>`, without it the
`annotations_of` in the constraint does.

### 5. `^^\(tmpl)<args>` in injected tokens

When entity tokens are materialized, `^^ \(r)` became the token `r` alone
(so `[: :]`-free reflection operands are the reflection itself); for a
template followed by `<` that read `^^\(tmpl)<T>` as `r < T >` ("expected
primary-expression before '>'"). Now the token stays an entity token for
the template when the entity is a template (or an overload set of them)
and `<` follows, so `^^` applies to the template-id
(`annotate-template-id.C`, the `nonstatic_data_members_of
(^^\(tmpl)<T>, ...)` spelling of scratch/hashlazy/h.C).

### Known limits

KNOWN_ISSUES 282-286.

## Upstream fixes

Fixes to upstream GCC code (not to this project's additions), each a small
commit of its own so it can be sent upstream or dropped when upstream has it.

### Expansion statement outside a template: clobber with `error_mark_node` type

`template for (constexpr lit n : arr) return n.c_str ();` in a non-template
function ICEd in `useless_type_conversion_p` (tree check, checking builds
only; `verify_gimple_in_seq` after gimplification).  Outside a template the
parser parses the body as a template, then `finish_expansion_stmt`
(`cp/pt.cc`) lowers it with a new decl per iteration and sets the type of the
original for-range-declaration decls to `error_mark_node`.  Those decls stay
in the `BIND_EXPR_VARS` of the enclosing `sk_template_for` scope.  The
implicit object argument `&n` of the member call made the original `n`
`TREE_ADDRESSABLE`, so `is_gimple_reg` is false and `gimplify_bind_expr`
emits an end-of-scope clobber `n = {CLOBBER(eos)}` with `error_mark_node`
type.  Reading `n.p` does not take the address, so it compiled.

Fix: `finish_expansion_stmt` also clears `TREE_ADDRESSABLE` on those decls
(the range decl and the structured-binding decls).  Not fixed upstream as of
the base 871ec62eab32 (2026-11-22, which has PR124488); no upstream report
found.  Test: `g++.dg/cpp26/expansion-stmt46.C` (destructuring over an
array and a tuple, iterating over `std::array`, non-constexpr and
structured-binding range decls, member functions returning pointers and
class values, a function template).  Found by metalib's `class_test`.

### Dependent splice types compared structurally: `reflect/diag2.C` expectation

Not a fix but a deliberate change of upstream behaviour, recorded here
because it changes one upstream reflection test.  c9614e5ad14 (from
metalib's `patches/gcc-reflect-splice-scope-comptypes.patch`) gives
`SPLICE_SCOPE` structural equality and compares two of them in
`structural_comptypes` by `SPLICE_SCOPE_TYPE_P` and `cp_tree_equal` of the
splice expressions.  Upstream every `typename [:R:]` is a distinct type.
In `g++.dg/reflect/diag2.C` (`typename [:R:] r{1}; typename [:R:] r{2};`
in a template) the two declarations therefore have the same type, and
`duplicate_decls` says "redeclaration of '[: R :] r'" / "previously declared
here", exactly as for `T r{1}; T r{2};`, instead of upstream's "conflicting
declaration" / "previous declaration as".  The test expectation is updated
with a comment; what it checks (splice types print as `[: R :]`) is
unchanged.  It was the only reflect/* test affected (6 unexpected failures
before, 0 after).

## Decorators on members of class templates; access of spliced functions

Branch `template-member-decorators` on `a35b6f74241` (integration-5),
user decisions of 2026-12-02. Tests: `decorators/member-template-void.C`,
`member-template-handler.C`, `member-template-after-head.C`,
`member-template-neg.C`, `token-injection/splice-access-fn.C`; the
motivating case is examples/mixin (`vector_mixin<T>` now uses decorators,
mixin.hpp calls spliced functions directly).

### 1. Void decorators on members of class templates

`template <class T> class M { @mark void f(); };` gave "sorry,
unimplemented: decorators in a templated entity".

- **Parse** (`cp_parser_decorated_declaration`, `where == 1` with
  `processing_template_decl` in a class with template info: a class
  template, a partial specialization, a class nested in one): the member
  is parsed as written; the new member (`cp_decorated_new_entity`) and the
  decorators are registered under the class pattern
  (`decorated_template_members`, `cp_decorated_register_template_member`).
  All decorators are taken as void here: whether a call returns void may
  depend on the template parameters (a lambda in the operand,
  `mixin::inject{ .predicate = [](info) consteval {...} }`).
- **Run**: `cp_decorated_class_instantiated` (end of
  `instantiate_class_template`) runs, in the order of declaration, the
  decorators of each registered member on the member of the instantiation
  (`cp_decorated_instantiated_member`: same `DECL_TI_TEMPLATE` for
  functions and static data members, same name for data members), with the
  decorator expressions substituted with the class's arguments, then the
  void decorators of the class itself (so a class decorator sees what the
  member decorators annotated). Once per specialization, when it is
  completed.
- A decorator whose call (after substitution) does not return void:
  "decorators that replace a member of a class template are not
  implemented yet", at the instantiation. A replacing decorator would have
  to add members to a complete class.
- They run per instantiation (`cp_metaclass_run_void` with `member_p`):
  injecting into a namespace is allowed (it was the error of "annotate and
  query-driven completion" before 2026-12-04); `annotate` on the member is
  the way to give information to queries.
- **Member templates, decorator before the template-head**
  (`@record{1} template <info target> int handler() const;` in a class
  template): runs once per instantiation of the class, on the member
  template of that specialization (a reflection of `M<int>::handler`, a
  template; found by `most_general_template`); member function and
  variable templates. The motivating use, recording the template on its
  class, `annotate (parent_of (tmpl), reflect_constant (entry{ .handler =
  tmpl }))`, then `m.template [: e.handler :]<^^x>()` and `substitute
  (e.handler, {...})` (`member-template-handler.C`, also for a plain class,
  where round 3 already ran it once at the definition). A replacing
  decorator there is the error above.
- **Member templates, decorator after the template-head** (`template
  <class U> @d int h(U) const;`): already worked inside class templates
  through the round 2/3 path (`cp_parser_single_declaration`,
  `cp_decorated_register`): a void one runs per used specialization of the
  member template, a replacing one transforms each specialization
  (`member-template-after-head.C`).
- Nested classes, member class templates and member typedefs of class
  templates: "decorators on this member of a class template are not
  implemented yet".

### 2. A spliced member function is not access-checked

[class.access.base]/5: a member designated by a splice-expression is
accessible. `s.[: r :]` for a private data member was not checked (no
member lookup), but `[: r :]()` and `s.[: r :]()` for a private member
function were: `build_over_call` checks the access of the selected
function. The call whose callee is a splice (the token before `(` is `:]`)
is now built under `dk_no_check` (cp_parser_postfix_expression); in a
template the `CALL_EXPR` is marked `CALL_EXPR_SPLICE_P` (TREE_LANG_FLAG_1)
and `tsubst_expr` does the same at the instantiation, for non-dependent and
dependent reflections. `reflect/*` before and after: see the report of the
branch (no change in its results).

### Known limits

KNOWN_ISSUES 287-291.

## Decorated function templates as template code; decorator grammar

> **Superseded** by "Decorators on the open entity" (branch
> `open-entity`): §1 (the result for a specialization) and §7 (annotations survive
> replacement) are gone; §4: decorator macros expand on the open entity
> when the decorators run; §5/§6: no redefine, no `when`, add_members takes
> effect at once, on_instantiation runs while the specialization is open.

Branch `decorator-grammar` on `combo2-fixes`. User decisions (approved
2026-12-02). Tests: `decorators/fn-template-template-code.C`,
`member-template-template-code.C`, `grammar.C`, `neg-grammar.C`;
`diag-reserved-names.C` updated.

### 1. The result for a specialization is template code

Before, the result of the decorators of a function or variable template
specialization (decorator after the template-head) was parsed as
non-template code in a reserved namespace, preceded by tokens that bound
the template parameter names to the arguments (`using T = A;`,
`constexpr auto N = 3;`): both branches of `if constexpr` were checked,
packs and template template parameters were not bound, `requires`
expressions that do not hold were hard errors.

Now, as for the part of a block that waits for the instantiation (Design
round 2026-12-02 e, section 1), the result is parsed as template code and
then substituted:

- `cp_decorated_parse_ns` gets the template's parameters:
  `cp_push_decorated_template_parms` (`pt.cc`) puts them in scope in the
  reserved namespace (`push_inline_template_parms_recursive`), and the
  parser of the result starts with `num_template_parameter_lists` set, so
  each declaration of the result is a template with these parameters.
- `cp_decorated_specialize` replaces, in what the result declares under the
  template's name, every template with these parameters by its
  specialization with the arguments of the decorated specialization
  (`instantiate_template`): overload resolution among the transformed
  functions is unchanged (they are functions, not templates), and a
  variable template gives the variable.
- The pushed parameters get the specialization's arguments as default
  template arguments: a helper the result declares (`static R impl(...)`
  next to the function) is also a template, and a call to it from the
  transformed function would not deduce its parameters; with the defaults
  it is the specialization with the same arguments.
- Member function templates and static data member templates
  (`cp_decorated_parse_class`): the levels of enclosing class templates
  are bound by name as before (`cp_bind_template_parms` on the outer
  levels only); the parameters of the member template of the class
  specialization (`DECL_TEMPLATE_PARMS (DECL_TI_TEMPLATE (spec))`, one
  level, lowered when the class is a specialization of a class template)
  are pushed inside the class scope, the result's members are member
  templates, and `cp_decorated_specialize` specializes them with the
  innermost arguments. `cp_decorated_class_entity` and the member check
  accept member variable templates; the fields hold the pattern of a
  member template, which is mapped to its template.
- Overload resolution on the declaration as written and the
  discard-and-re-resolve rule are unchanged. What changes is what is
  checked when the transformed form is tried: its declaration (the
  signature) only. An error in its body is an error of its instantiation,
  as in any template (before, the body was parsed when the result was
  parsed and an error discarded the candidate).
- Diagnostics: the transformed specialization prints as a specialization,
  `'int C::h<int>(T) const [with T = int]'`.
- Class templates with decorators (per-instantiation prototypes,
  `cp_metaclass_instantiate`) are not changed: their written body is
  injected into the class instantiation with the parameters bound
  (`cp_begin_class_instantiation_injection`), a different mechanism;
  making it template code would mean instantiating a class template made
  for each instantiation, not a cheap change.

### 2. Decorator grammar

    decorator:
        @ ::opt nested-name-specifier-opt unqualified-name template-args-opt call-opt
        @ ( expression )

with at most one call. `cp_parser_decorator` (`parser.cc`):

- `@(`: an expression in parentheses.
- otherwise a name is required ("expected a name or '(' after '@'"); it is
  parsed with `cp_parser_primary_expression` (an id-expression, qualified
  or a template-id) and, if a `(` follows, one call
  (`cp_parser_parenthesized_expression_list`, `finish_call_expr`).
- the next token must be able to follow a decorator (`@`, a name, a
  keyword, `::`, `[[`, a splice, `~`, ...: `cp_decorator_follow_p`); else
  "a decorator is a name, possibly qualified and with template arguments,
  and at most one call of it; write any other expression in parentheses"
  (`@a.b`, `@x + y`, `@f()()`), and the rest of the expression is skipped
  up to a keyword that can begin a declaration.
- `::` after a decorator name continues the qualified name. When the
  `::` has white space before it (`@ns::d ::T f();`, found by the lexical
  scan `cp_decorator_extent`) and the longer name does not parse, or the
  parse stops at that `::`, the error says so and points to the
  parenthesized form `@(ns::d) ::T f();`; parsing resumes at the `::`.
- Attributes before the decorators (`[[nodiscard]] @d int f();`):
  `cp_parser_decorator_next_p`, used at the four places where decorators
  are recognized, scans the attribute-specifier-seq and the decorators
  lexically and moves the attributes after the decorators
  (`cp_decorator_rotate`: in the lexer buffer and in its pristine copy, so
  `declaration_tokens_of` sees `[[nodiscard]] int f();`). Attributes after
  the decorators need nothing. Both also after a template-head and in a
  class.
- No existing test used another form after `@`.

KNOWN_ISSUES 292-297.

### 3. Braced-init-list decorators

`@T{...}` (also `@ns::T{.x = 1}`, `@tag<int>{1, 2}`, a class template
deduced: `@tag{4, 5}`): after the name, one braced-init-list instead of
the call makes the decorator object (designated initializers allowed),
which is then called with the reflection like any callable. The lexical
scan (`cp_decorator_extent`) marks a braced group after the name;
`cp_parser_decorator` then parses a simple-type-specifier and
`cp_parser_functional_cast`, as a postfix-expression does for `T{...}`.
One only: `@T{}{}`, `@T{}()`, `@T(){}` get the "parenthesize" error.
Test `decorators/grammar-braced.C`, `neg-grammar.C`.

### 4. Decorator macros

User decision: a decorator macro is a distinct kind,

    consteval std::meta::token_sequence m(std::meta::token_sequence args,
                                          std::meta::info target);

written after `@` with or without `!`: `@m(...)`, `@m{...}`, `@m[...]`,
`@m` (empty arguments), qualified names and template-ids
(`@ns::m<1>{...}`). `args` are the bracketed tokens, not parsed; `target`
reflects the prototype of the declaration.

- Recognition by lookup (`cp_decorator_macro_kind`): the name is parsed as
  a primary expression (for the braced form tentatively, then as a type if
  it is not a decorator macro); if every function it names has the
  signature above (consteval, not an object member function), it is a
  decorator macro (`cp_parser_decorator_macro` collects the tokens and
  returns a TREE_LIST: functions, TREE_VEC of the TOKEN_SEQ and the
  location); a mix: "names decorator macros and other functions"; `!`
  after anything else: "is not a decorator macro".
- `cp_parser_decorated_declaration`: if the decorators include a macro
  call, `cp_parser_macro_decorated_declaration` parses the declaration once
  as the prototype (`cp_parser_decorated_prototype`, factored out of the
  namespace/class scope path), expands every macro decorator with that
  prototype as target (`cp_decorator_macro_apply`), and reads the
  expansion (a buffer with "in expansion of macro" context) as decorators
  and attributes (`cp_decorator_expand`); macro decorators in it are
  expanded again, to a fixpoint (256 deep: "decorator macros nested more
  than 256 deep"); an empty expansion adds nothing; anything else than
  decorators and attributes is an error. Then the declaration is parsed
  again from its tokens, preceded by the attributes of the expansions,
  with the resulting metafunction decorators
  (`cp_parser_decorated_declaration_1`, the former body).
- Order: the existing split (`cp_metaclass_split_void`, a stable
  partition: replacing ones bottom-up, void ones after them, also
  bottom-up). The "void decorator below a replacing one" warning is not
  given for decorators that an expansion made (`decorators_generated`).
- Not at block scope, after a template-head or in a templated entity
  (error).
- Tests: `decorators/decorator-macro.C`, `neg-decorator-macro.C`.

### 5. Structured decorator results

(Branch `on-finalize`: `then` is renamed `on_finalize`, there are no void
decorators, and `on_class_completing`, `on_definition`, `on_derived` are
added: see "No void decorators; on_finalize, on_class_completing,
on_definition, on_derived" at the end.)

User decision. `<meta>`:

    enum class when { now, deferred };
    struct decorator_result { int kind; info tokens; when timing;
                              info metafn; info next;
                              consteval decorator_result
                              with_next(decorator_result) const; };
    keep(), redefine(ts, when = now), add_members(ts, when = deferred),
    define_outside(ts), then(info metafn)

`tokens` holds the reflection of the token sequence (`token_sequence` has
a private member, so a member of that type would make `decorator_result`
non-structural and `reflect_constant` of it, which `with_next` needs,
impossible). `next` is `reflect_constant` of the next result.

- `cp_metaclass_apply_ops` calls a decorator and returns its operations
  (`cp_decorator_result_ops` walks the chain by reading the fields of the
  constant); a `token_sequence` result is `redefine(ts, now)`.
- `cp_metaclass_chain` (namespace and class scope) keeps the tokens of the
  declaration and the prototype: `now` operations change the tokens
  (redefine: replaced; add_members: inserted before the `}` that closes
  the class body, `cp_decorator_add_members`) and mark the prototype
  stale; it is parsed again (`cp_parser_metaclass_stage`) only before the
  next decorator or check needs it, so decorators that only defer run on
  one prototype. `deferred` operations are applied to the tokens after
  all decorators, in order; `define_outside` tokens are appended after
  the final declaration; `then` metafunctions are kept
  (`decorator_thens`, saved around nested declarations) and run on the
  final entity after it is parsed (`cp_metaclass_run_thens`), in order,
  before the void decorators; their results may be void, keep,
  define_outside (parsed at once after the declaration) or then (queued),
  anything else is an error.
- `add_members` on a declaration that is not a class definition: error.
- Elsewhere (block scope, decorated class templates, transformed function
  templates: `cp_metaclass_apply`), only keep and redefine-now results.
- Mangling: a template parameter object of type `decorator_result` holds a
  reflection of a token sequence, which had no mangling ("sorry,
  unimplemented: mangling a token sequence"). Now `tk Lj <count> E Ly
  <FNV-1a 64> E <template-arg>* E`, the hash of the canonical spelling as
  for the unparsed tokens of a waiting macro call
  (`cp_token_seq_mangle_parts`).
- The optional<token_sequence> result form was implemented and then
  dropped (user decision: `keep()` says "no replacement").
- Performance smoke test (`-fsyntax-only`, loaded machine, user time above
  the 8.0-8.2 s of the empty file): 20 decorators adding a member each to
  one class, deferred `add_members` and token_sequence results that re-emit
  the class both about 0.7-1.0 s; 60 decorators: 0.1-1.3 s /
  134 MB against 0.8-2.4 s / 142 MB. The deferred form parses one
  prototype instead of one per decorator.
- Tests: `decorators/decorator-result.C`, `neg-decorator-result.C`.

KNOWN_ISSUES 298-303.

### 6. Decorator results on templates; define_outside into a namespace

User decision: the same `decorator_result` for decorators before the
template-head (target: the template) and per specialization (written
after the head, or attached with `on_instantiation`).

- New field `ns` and `define_outside(ts, info ns = {})`: every
  define_outside is a namespace injection right after the final
  declaration (`cp_decorator_define_outside`: `push_to_top_level`, the
  namespace, a parser of its own), into `ns` or, if null, into the
  namespace that encloses the declaration (the outermost class). Before,
  the tokens were appended to the final declaration's tokens, which put
  them in the class for a member.
- New operation `on_instantiation(info metafn)` (kind 5): for a class
  template, recorded on the final template after it is parsed
  (`decorated_on_instantiation`, `cp_decorated_add_on_instantiation`); the
  metafunction runs on each specialization when it is completed
  (`cp_decorated_class_instantiated`, after `finish_struct_1`), with the
  per-specialization rules.
- Before the head: `add_members` applies to a class template (the tokens
  are inserted into the template's tokens, so they may name the
  parameters); `redefine` replaces the whole template declaration;
  `define_outside` is injected once after the final template; `then`
  runs once on the final template and its results may also be
  `on_instantiation`.
- Per specialization (`cp_decorated_specialization_ops`): `add_members`
  adds to the completed specialization (`cp_decorated_add_members_now`,
  the reopening of `cp_decorated_parse_class` without renaming: member
  functions, static data members, friends); `then` runs on it; `redefine`
  is only for decorators written after the head (it replaces the
  per-instantiation prototype, as before); `define_outside` is an error
  ("needs -fdecorator-eager-instantiation", an option that does not exist
  on this branch). Written after-head decorators give their add_members
  and then operations to `cp_metaclass_instantiate`, which passes them to
  the completion hook (`instantiate_class_template` keeps them in a
  local).
- Function templates: `add_members` is an error.
- The motivating case works: `@hashable template <class T> struct Box`,
  hashable returning `define_outside(<std::hash partial specialization>)
  .with_next(on_instantiation(^^add_hash_friend))`, the friend added to
  each completed specialization; hashing Box<int>, Box<long> (hash named
  before the specialization is complete) and Box<short> (inside a
  function template's instantiation), the orders of t16.
- `find_member_slot` asserted when a static data member was entered by
  hand into a reopened class that already had its binding; the binding is
  checked first.
- Tests: `decorators/decorator-result-templates.C`,
  `neg-decorator-result.C`.

KNOWN_ISSUES 304-306.

### 7. Annotations survive replacement

User decision, in the user's formulation (branch `on-finalize`): **the
final entity's annotations are the annotations of the prototype when all
decorators have run, plus the annotations written in tokens supplied by a
`redefine`; annotations written in the original tokens are not counted
again when the original tokens are parsed again** (keep, add_members).
What follows is how this is implemented (unchanged).

`cp_metaclass_chain` collects the annotations of every
prototype it parses (`cp_collect_annotations`: the first, and each one
parsed again after a `now` edit), without duplicates (equal type and
`cp_tree_equal` values), into `decorator_annotations` (saved around
nested declarations). After the final declaration,
`cp_transfer_annotations` adds them to the final entity (decl attributes,
or the type's for a class, the pattern's for a template) when it has the
same name and kind as the prototype, skipping equal annotations it already
has (written again by the result's tokens); otherwise "annotations of 'x'
are lost: the decorator's result does not declare 'x'" (warning).
`std::meta::annotate` does not exist on this branch; annotations it would
add to a prototype are collected the same way. Only at namespace and class
scope (the chain of section 5). Test `decorators/annotations-survive.C`.

## Integration of decorator-grammar (integration-6)

> **Superseded** by "Decorators on the open entity" (branch
> `open-entity`): the remapping of prototype entity tokens and the annotation
> collection after each decorator are gone.

decorator-grammar was based on combo2-fixes; merged after annotate and
template-member-decorators (up to a01a6d23df4). Changes beyond the textual
merge (commit "Merge fix: decorator-grammar with annotate and member
decorators"):

- `cp_decorated_class_instantiated` (parser.cc) does, in order: the
  operations of the class's own decorators of the specialization
  (`cp_decorated_specialization_ops`: add_members, then, on_instantiation),
  the void decorators of its members (template-member-decorators), its own
  void decorators. Void decorators run last (KNOWN_ISSUES 300).
- define_outside from a decorator of a specialization (after the
  template-head, a `then` of it, `on_instantiation`): allowed (since
  2026-12-04 without `-fdecorator-eager-instantiation`; the own-class error
  `cp_spec_define_outside_ok` is gone); injected by `cp_spec_define_outside`
  into the given namespace or the namespace of the class.
- The add_members and define_outside of a decorator after the
  template-head are kept with the prototype they ran on;
  `cp_remap_proto_tokens` makes entity tokens that name the prototype name
  the completed specialization (an `add_members` hidden friend taking
  `const \(cls)&` was a friend of the prototype type before; the branch's
  test only used `sizeof(\(cls))`).
- `cp_metaclass_apply_ops` evaluates with `cxx_decorator_evaluation` and
  `cxx_eval_outermost_constant_expr` (constexpr.cc) marks a non-void
  immediate call made in a decorator evaluation as one that may have
  effects (as it did for void ones): `std::meta::annotate` works in
  decorators that return a result and in `then` / `on_instantiation`
  metafunctions; `cp_metaclass_chain` collects the prototype's annotations
  after each decorator, so annotations added by annotate survive
  replacement. `queue_injection` there is an error (nothing drains it).
- `decorators/member-template-after-head.C` (template-member-decorators):
  the replacing decorator's result has no template-head of its own (the
  result is template code with the member template's parameters in
  scope, decorator-grammar).
- Tests: `decorators/merge6-annotate-redefine.C`,
  `merge6-eager-define-outside.C`, `merge6-own-class-neg.C`,
  `merge6-member-forms.C`.

## deannotate, allow_duplicates, at_runtime

Branch `annotate-extras` on `a35b6f74241`, user decisions of 2026-12-02.
Tests: `decorators/deannotate-basic.C`, `deannotate-neg.C`,
`at-runtime-basic.C`, `at-runtime-dup.C`, `at-runtime-tu.C` (+
`at-runtime-tu2.cc`), `at-runtime-neg.C`, `at-runtime-ns.C`.

### 1. `std::meta::deannotate (info entity, info value)`

> **Dropped** (branch `remove-2`, see "remove-2" at the end): `remove` of
> each matching annotation from `annotations_of` replaces it; the builtin
> is gone, `cp_deannotate_entity` stays.

`<meta>` wrapper of `__builtin_deannotate` (`CP_BUILT_IN_DEANNOTATE`,
evaluated by `cxx_eval_annotate` with the builtin code; the removal is
`cp_deannotate_entity` in reflect.cc, a function of its own next to
`cp_annotate_entity` so that the changes to annotate stay small).

- Removes **every** annotation of the entity equal to `value`: same type
  and the same value (`cp_tree_equal` of the evaluated constants, the
  duplicate check of annotate; `value` is converted like the operand of
  `[[=v]]` on a dummy declaration first, so `reflect_constant (3L)` does
  not remove `[[=3]]`). Annotations written in the source and ones added
  by annotate alike; none there: nothing.
- Same entities, same places and same errors as annotate ("'deannotate'
  not evaluated from 'consteval' block, decorator or macro", "first
  argument of 'deannotate' does not represent ...", "second argument of
  'deannotate' does not represent a value"); never in a speculative
  evaluation; the evaluation is state-dependent.
- A class is completed first (as `annotations_of` does), so the
  annotations an instantiation brings, and those its decorators add, are
  there to be removed.
- The attribute chain may be shared (variants of a class, declarations):
  it is not changed in place; the part up to the last matching annotation
  is copied without the matching ones, the rest is shared; every variant
  that had the old chain gets the new one.
- Visible to every later query; values computed before keep their answers
  (KNOWN_ISSUES 282).
- Class templates: not annotatable on this base (KNOWN_ISSUES 284), so
  not deannotatable either (308).

### 2. `annotate (info entity, info value, bool allow_duplicates = false)`

With `true` the wrapper calls `__builtin_annotate_dup`
(`CP_BUILT_IN_ANNOTATE_DUP`): `cp_annotate_entity` gets a defaulted
`allow_dup` argument that skips the equality check, and the annotation is
always added. `deannotate` then removes all equal ones (one rule, the
simplest to explain).

### 3. `std::meta::at_runtime (token_sequence stmts, bool allow_duplicates = true)`

The statements run during the dynamic initialization of the translation
unit, in no guaranteed order (relative to each other and to the other
initializers).

- **Where**: wherever `queue_injection` is allowed (consteval block,
  decorator, macro; not in a speculative evaluation): elsewhere
  "'at_runtime' not evaluated from 'consteval' block, decorator or macro".
  Also from a **per-instantiation decorator of a class template**, which
  otherwise may only change its own class: at_runtime declares no visible
  entity (the variable below cannot be named, is not found by lookup nor
  by `members_of`, and has internal linkage), so nothing that the rest of
  the program can observe at compile time depends on the order of
  instantiation; only the order in which the statements run could, and
  that order is unspecified anyway. A specialization's decorator runs once
  per specialization, so its statements are queued once per
  specialization per translation unit.
- **How**: `cxx_eval_at_runtime` puts `COMPOUND_EXPR (ns, seq)` on the
  evaluation's injection queue with `allow_duplicates` as the
  `TREE_PURPOSE`; when the evaluation succeeds,
  `cxx_eval_outermost_constant_expr` moves these entries out of the queue
  to `cp_queue_at_runtime` (parser.cc), which copies the tokens (the store
  of a sequence can be appended to later) and keeps them in order. The
  drains of `queue_injection` never see them, which is why the
  per-instantiation rule does not apply. A failed evaluation queues
  nothing.
- **Duplicates**: with `allow_duplicates == false`, nothing if a token
  sequence equal to this one (`token_seqs_equal_p`, the `==` of token
  sequences, bound elements included) was queued by at_runtime before in
  the translation unit (with either value of the flag); with `true` (the
  default) every call runs. The asymmetry with annotate is deliberate:
  annotations are a set (an equal one adds nothing, so annotate checks by
  default); at_runtime statements are actions (they run each time unless
  asked otherwise).
- **Emission**: `cp_emit_at_runtime` (parser.cc), called when the parser
  reaches the end of the translation unit and in each round of
  `c_parse_final_cleanups` after `instantiate_pending_templates` (for a
  decorator of a specialization instantiated there), parses each queued
  sequence, wrapped, with `cp_inject_into_namespace`:

  ```cpp
  [[maybe_unused]] static const bool __at_runtime.N = ([] { STMTS } (), true);
  ```

  The wrapper is lexed by `lex_text_into_tokens` and its placeholder
  identifier replaced by `__at_runtime.N`, which cannot be written; the
  `namespace_members_of` walker skips variables named `__at_runtime.*`.
  The variables come last in the translation unit, so in this
  implementation they run after the other dynamic initializers of the
  translation unit, in the order of the calls (not guaranteed).
- **Names** in the statements are looked up at the end of the translation
  unit in (user decision, consistent with define_outside's default): from
  a consteval block, the namespace enclosing the block; from a decorator,
  the namespace enclosing the **decorated declaration** (for a member, the
  namespace enclosing the outermost class), not the namespace of the
  decorator function, which typically lives in a library namespace
  (`cxx_at_runtime_namespace`, set by `cp_metaclass_run_void` to
  `decl_namespace_context` of the entity); from a macro expansion, the
  namespace where the expansion happens (`current_namespace` during the
  evaluation). Entities of the calling context are best interpolated
  (`\(r)`). Test: `at-runtime-ns.C` (decorator in `lib`; a class, a member
  function and a class template in `app`; `reg()` unqualified finds
  `app::reg`).
- **Diagnostics**: the buffer of the wrapped tokens is marked
  (`injected_buffer::at_runtime`, reported by `next_token_injection_site`),
  so an error in the statements is reported at the token and followed by
  "in code queued by at_runtime here" at the call.

### Known limits

KNOWN_ISSUES 308-311.

### annotate-extras with decorator-grammar (integration-6)

> **Superseded** by "Decorators on the open entity" (branch
> `open-entity`): the bullet on annotations surviving replacement with deannotate is
> moot.

Commit "Merge fix: annotate-extras with decorator-grammar":

- `cxx_at_runtime_namespace` is set for every decorator evaluation, not
  only void decorators: `cp_metaclass_apply_ops` (decorators that return
  a token_sequence or decorator_result, then and on_instantiation
  metafunctions) and `cp_decorator_macro_apply` (decorator macros, which
  are now decorator evaluations too: annotate and at_runtime work there,
  queue_injection is an error). The namespace is
  `cp_decorated_runtime_namespace`: the namespace enclosing the entity,
  outside the reserved namespaces of prototypes
  (`__details_metafunction_generated::__N`).
- Annotations survive replacement with deannotate: before each decorator
  of the chain the carried annotations are put on its prototype, and
  afterwards the carried set is what the prototype has; annotations a
  decorator removed are kept in `decorator_removed` and removed from the
  final entity (`cp_deannotate_entity`) unless a later redefine replaced
  the tokens (KNOWN_ISSUES 312).
- Tests: `decorators/merge6-at-runtime-results.C` (output `9 0 4`),
  `merge6-deannotate-replace.C`.

## Entity tokens for member templates in template arguments

*(Superseded 2026-12-04: see "Interpolation takes no plain values; interpolated reflections parse as a splice".)* `^^\(r)` in injected tokens became the token `r` itself: a REFLECT_EXPR
whose handle is the bare TEMPLATE_DECL. As a template argument inside a template, e.g.
`template <class... A> void k(A&&...) { this->h<^^\(r)>(); }`,
`convert_nontype_argument` calls `instantiate_non_dependent_expr`, which
substitutes null arguments. The REFLECT_EXPR case of `tsubst_expr`
recurred into the handle, and the TEMPLATE_DECL case sends any member
function template to `tsubst_template_decl`. For a variadic member
template of a non-dependent class (`std::vector<int>::emplace_back`,
whether defined in or outside the class), substituting into its
DECL_TI_ARGS rebuilt the `U...` pack, so the arguments differed and
`retrieve_specialization` asserted on the depth. The REFLECT_EXPR case
now leaves a TEMPLATE_DECL handle alone when it is a member of a class
that does not use template parameters; a member template of a dependent
class is substituted as before. Test:
`token-injection/entity-token-member-template-nttp.C`.

## No void decorators; on_finalize, on_class_completing, on_definition, on_derived

> **Superseded** by "Decorators on the open entity" (branch
> `open-entity`): §1: no prototype parse; §4: on_class_completing also from a class's
> own decorator, per specialization before completion; §6: on_derived
> runs in the first round of the work queue; §7: one path for class
> templates (decorators on the open specialization).

Branch `on-finalize` on `e086a38d8ff`, user decisions of 2026-12-02.
Tests: `decorators/queue-injection-result.C`, `on-finalize-order.C`,
`on-class-completing.C`, `neg-on-class-completing.C`, `on-definition.C`,
`on-derived.C`; every test that used a void decorator converted (list in
the report of the branch: the void function became `NAME_fin` and
`NAME` returns `on_finalize(^^NAME_fin)`; annotate-only markers return
`keep()`).

### 1. Every decorator returns a result

A decorator returns `std::meta::decorator_result` or `token_sequence`
(`redefine(ts, now)`); a call of type `void` is an error at the evaluation
(`cp_metaclass_apply_ops`, mode 0): "a decorator must return
'std::meta::decorator_result'; use 'keep()' or 'on_finalize(...)'". A
former void decorator is `on_finalize(^^itself)`: its work runs on the
final entity. `cp_metaclass_split_void`, `cp_metaclass_run_void`, the
"void decorator below a replacing one" warning, `decorated_class_voids`
and `decorators_generated` are gone.

Consequences:

- Every decorated declaration parses a prototype (there is no "only void
  decorators" path any more): one extra parse per decorated declaration
  that used to have only void decorators. Not optimized: reusing the
  prototype as the final entity when no decorator changed the tokens
  would need moving it out of its reserved scope. A `keep` result does
  not mark the prototype stale (no re-parse before the next decorator);
  the transformed function template path (`cp_decorated_transform`) and
  the per-instantiation class path (`cp_metaclass_run`) skip the re-parse
  for `keep` as well (`cp_metaclass_apply`'s `kept`), and a function
  template specialization whose decorators all keep is its own
  transformed entity.
- A decorator that only annotates returns `keep()`: the annotation on the
  prototype carries over (section 7 of the decorator-grammar notes).
  Work that needs the final entity goes into an on_finalize metafunction
  (which may return void).
- `@d struct S;` (a class only declared) may be decorated now (for
  on_definition); `add_members` on it is the usual error.

### 2. queue_injection in decorators

`cp_injections_to_ops`: what an evaluation queued becomes operations after
those of its result: `queue_injection(ts)` is `define_outside(ts)` (the
namespace enclosing the declaration; for a member the outermost class's),
`queue_injection(ns, ts)` is `define_outside(ts, ns)`, and
`queue_injection(cls, ts)` with CLS the class the evaluation is about is
`add_members(ts, deferred)` for a decorator (mode 0) and for an
on_class_completing / on_derived metafunction (mode 2); for an on_finalize
metafunction (mode 1, the class complete) it is the old injection into
the complete class (friends only, `cp_inject_into_class`), internal kind
100095. Another class: the existing "allowed only from a decorator of that
class" error. Decorator macros: what `cp_decorator_macro_apply` converts
is kept in `decorator_macro_ops` and applied by the chain of the
declaration (also when the macros expand to no decorator). The operation
carries the location of the `queue_injection` call. Same legality as
define_outside: allowed per specialization (since 2026-12-04 without
`-fdecorator-eager-instantiation`).

Change for former void decorators: their `queue_injection(ts)` went to the
global namespace; in an on_finalize metafunction it is define_outside, the
enclosing namespace (`exit-formattable.C` now writes
`queue_injection(^^::, ...)` for its `std::hash` specializations).

### 3. on_finalize (formerly then)

`std::meta::on_finalize(info metafn)` (kind 4) is `then` renamed; `then`
is removed. All on_finalize metafunctions of a declaration run after it is
final, in the order they were attached: decorators in the order they
apply, within a result the order of its chain; those an on_finalize
returns run after all of them (`cp_metaclass_run_thens`).

When: a queue of pending work (`decorator_fin_queue`, `cp_fin_push`,
`cp_fin_drain`) is run once no decorated declaration is being parsed
(`decorator_fin_hold`) and no class is being defined
(`num_classes_being_defined`): for a namespace-scope declaration right
after it; for a member when the outermost class is complete and its
member function bodies are parsed (the drain at the end of
`cp_parser_class_specifier`). The operations of a decorated declaration
are inserted before those its members queued while it was parsed, so a
class's on_finalize runs before its members'. define_outside of a member
decorator is in the same queue (it used to be injected at once, inside the
incomplete class's scope). In a prototype (`decorator_proto_depth`: the
prototype parses of `cp_parser_decorated_prototype`,
`cp_parser_metaclass_stage`, block scope, `cp_parser_metaclass_class`
with `hidden`) nothing of this runs; it runs for the final declaration.

Results of an on_finalize metafunction (mode 1): keep, define_outside,
on_finalize, on_definition, on_derived (a class), on_instantiation (a
class template), and `add_members` for a complete class (it is reopened:
member functions, static data members, friends; `cp_decorated_add_members_now`).

The full order for a class: class decorators on the prototype; the real
class body parsed, member decorators run (each on its own prototype in a
reserved class); at `}` the members' on_class_completing metafunctions
(declaration order), then the on_derived ones of the bases; the class is
completed; the class's on_finalize; the members' on_finalize.
`on-finalize-order.C` checks `abcdoo|Cfg`.

### 4. on_class_completing

`std::meta::on_class_completing(info metafn)` (kind 6; the name says the
timing: while the class is being completed). Only for decorators of
members (`cp_metaclass_chain` with `member_p`; elsewhere "applies to a
decorator of a member"). `cp_decorated_dispatch_thens` records the
metafunction with the class being defined (`decorator_class_complete`);
`cp_decorated_class_closing`, called in `cp_parser_class_specifier` before
the closing brace is consumed, runs them in member declaration order with
a reflection of the class being defined (`cp_run_class_hook`, mode 2):
`add_members` (now and deferred alike) is parsed at once as members of
the class (`cp_parser_metaclass_final`, so the next metafunction sees
them); define_outside, on_finalize and on_definition are queued for after
completion; on_derived attaches to the class; `redefine` is an error
("cannot 'redefine' the class; use 'add_members'"); anything else an
error. In a prototype class nothing runs (the entries are dropped).

Members of class templates (`cp_decorated_class_instantiated`): the
decorators of a member run per specialization on the instantiated member
(as before) and must return keep, on_finalize, on_definition (as
on_finalize: the member of the specialization is not instantiated yet),
on_class_completing or define_outside (eager); redefine and add_members
are "decorators that replace a member of a class template or add to it
are not implemented yet". Their on_class_completing metafunctions run
**after the specialization is completed** (instantiate_class_template has
finished it), in member order: add_members reopens it like
per-specialization add_members (member functions, static data members).
The order per specialization: its own decorators' add_members /
define_outside; the member decorators; their on_class_completing; the
on_derived of its bases; its own on_finalize and on_instantiation; the
members' on_finalize.

`members_of` works on a class being defined. A member function with an
undeduced `auto` return type added there is not seen by a later
metafunction's `members_of` (`on-class-completing.C` gives its getters
the member's type).

### 5. on_definition

`std::meta::on_definition(info metafn)` (kind 7). When the decorators have
finished (when the operation is run from the queue, i.e. after the class
for a member): if the entity has its definition (`cp_entity_defined_p`: a
function with a body, defaulted or deleted; a complete class; any other
entity counts as defined) it runs like on_finalize; otherwise it waits
(`decorated_on_definition`, keyed by the FUNCTION_DECL, the pattern of a
function template, or the class type) and runs at the definition:
`cp_decorated_defined`, called after a function definition
(`cp_parser_function_definition_from_specifiers_and_declarator`: later
namespace-scope definitions and out-of-class member definitions) and
after `finish_struct` (a class declared first). A member function defined
in its class runs after the class is complete and the bodies are parsed,
so `function_body_of` / `body_tokens_of` work (`on-definition.C` makes a
traced copy of the function from its body). Results as on_finalize. If no
definition appears in the translation unit it never runs. In transformed
function templates and class template specializations it is on_finalize.

### 6. on_derived

`std::meta::on_derived(info metafn)` (kind 8): attaches the metafunction
to a class (`decorated_on_derived`, key the class type, or for a class
template the type of its most general template): from a decorator of the
class, or from an on_finalize, on_class_completing or on_derived result on
a class. Every class defined afterwards with it as a base, direct or
indirect, runs it at its closing brace before completion, with a
reflection of the derived class (`cp_decorated_class_closing` after the
members' on_class_completing; `cp_on_derived_collect` walks the bases
depth-first, the most basic first; each metafunction once per derived
class, also over several paths to the same base). Results as for
on_class_completing; it changes only the derived class. Inherited: a class
derived from a derived class runs it too (it walks indirect bases). A
derived class template runs it per specialization, after completion
(reopen, as above). Stateful: classes defined before the attachment are
not affected; the class it is attached to does not run it for itself.
`on-derived.C` registers D1, D2, a class with two paths to the base and
two specializations of a derived class template (5 registrations).

### 7. Class templates with decorators after the template-head

Without void decorators every class template decorator after the
template-head went through the per-instantiation prototype
(`cp_metaclass_instantiate`), where the template has no members until it
is instantiated: `Node<T>` inside the body named the hidden prototype
("'Node' is not a template") and out-of-class member definitions failed
("no declaration matches"). Decision (implementation, taken in the
user's absence): when every decorator after the head has a non-dependent
call type `std::meta::decorator_result` (`cp_decorator_result_call_p`,
checked without evaluation), the class template is an ordinary class
template and the decorators run on each completed specialization
(`decorated_class_specs`, `cp_decorated_class_spec_run`): add_members
reopens it, define_outside needs the eager flag, on_finalize /
on_definition / on_derived run in the order above; `redefine` is an error
("runs on the completed specialization and cannot 'redefine' it", note:
a decorator returning token_sequence runs on a prototype of each
specialization). Otherwise (a token_sequence decorator, a dependent
decorator expression) the prototype path is used as before.
`decorated_class_templates` (completion when named as a template
argument, "Instantiation order for void decorators") now covers every
class template with decorators after the head.

support/derive.hpp: `then` → `on_finalize`; after the template-head the
decorator now sees the completed specialization (no identifier), so
`hashable` / `formattable` do the on_instantiation work on it
(`has_template_arguments(r)`). examples/mixin: markers return `keep()`;
`inject` on a handler template returns
`on_finalize(substitute(^^record_handler, {reflect_constant(*this)}))`
(in a plain class the decorator runs on a prototype in a reserved class,
whose `parent_of` is not the mixin class).

KNOWN_ISSUES 313-322.
## Macro call performance

Pure implementation work; no semantics change. Measured release cost
before: a receiver macro `consteval seq inc(seq r, seq) { return ^^{
((\(r)) + 1) }; }` called as `(x + k).inc!()` cost ~30 µs per call against
~6 µs for the hand-written expression, almost all in `cp_macro_evaluate`
(the constant evaluation of the macro body: `__tokens_literal`, `__interp`,
the `token_sequence` constructor, each a constexpr call, plus overload
resolution for the two `__tokens_literal` arguments).

100096. **Probes.** `cp_macro_name_bang` looked up every unqualified name
   followed by `<` (to rule out `a < b > (c)` for variables) before
   scanning the template argument list; the lookup is now done last, once
   the `!` and bracket of a call follow. `cp_parser_splice_macro` returns
   at once for a name not followed by `!`, `<` or `::`. The probes went
   from ~2.4% to ~0.3% of the instructions of a TU that includes `<meta>`
   (callgrind; not visible in wall time of the checking build).
100097. **Arguments.** The receiver and arguments are still calls
   `std::meta::__tokens_literal (r)` (diagnostics print them that way), but
   after the first one, which `build_std_meta_call` makes, they are copies
   of its CALL_EXPR with the new argument in a new TARGET_EXPR
   (`build_token_seq_object`): no lookup or overload resolution.
100098. **`__interp` and `__tokens_literal` in the compiler.**
   `cxx_eval_call_expression` hands calls of `std::meta::__tokens_literal`
   and of the specializations of `std::meta::__interp` for a
   `token_sequence`, `info`, `token`, `operators` or `punctuator` operand to
   `cxx_eval_token_meta_call` (parser.cc), which does what `<meta>`
   defines them to do without binding parameters and evaluating the bodies
   and the constructor. The parse is unchanged (the library calls are still
   built, so overload resolution, instantiation and their diagnostics are
   as before); other operand types (values, strings, classes converting to
   `info` or `token_sequence`) still go through the library. Details that
   keep it identical:
   - the operand is evaluated where binding `_Tp&& __v` evaluates it (a
     prvalue is materialized there, so its errors have the same context),
     then read with the frame of the `__interp` call pushed on the
     constexpr call stack;
   - the result of `\(s)` is the operand's value unshared, of the return
     type, with CONSTRUCTOR_NO_CLEARING cleared, as any non-constructor
     call's result;
   - tokens made for `info`, `operators`, `punctuator` are at
     `cx_user_call_location`'s answer, the `__interp` call; when that call is
     itself in `<meta>`, the library is used;
   - a call whose argument is a constant (a reference to an object of
     static storage duration) is left to the evaluator, which caches its
     result and returns the first call's tokens (at the first location) to
     later calls; so is a call that would exceed `-fconstexpr-depth`;
   - with `-fchecking`, the first 16 calls of a TU (with an argument
     without side effects) are evaluated both ways and compared
     (`cxx_token_meta_call_same_p`).
   Fewer constexpr operations are counted, so `-fconstexpr-ops-limit` is
   reached later.
100099. **Template macros.** A raw-token or receiver macro (non-member,
   non-template, `consteval`, not deprecated, two by-value
   `token_sequence` parameters, returns `token_sequence`) whose constexpr
   body is only `return __tokens_literal (literal);` with interpolators
   that are only `__interp (p)` of its parameters is expanded by
   `token_seq_expr_substitute` with the receiver's and arguments' sequences
   for the placeholders, the code `cxx_eval_token_seq_expr` now shares; so
   the tokens (bound elements, parse cache and the append-to-store case
   included) are those the evaluation makes. The first call of each macro
   is evaluated and decides (`template_macro_literals`); with `-fchecking`
   the first 16 direct expansions of a TU are compared token for token
   with the evaluation (`gcc_assert`). Expression macros benefit when
   their implementation is such a macro (`sqe!` with `sq_impl`).
100100. `cp_expansion_location` makes one marked location, not two, for a
   one-token range.

Timings (checking `-O0` build-b, `-fsyntax-only`, user+sys, median of
3, seconds; `micro-hand` is the cost of `<meta>` alone):

| workload | before | after |
|---|---:|---:|
| micro c8 (`(x+k).m!()` ×8, 25 lines) | 2.25 | 2.06 |
| micro interp2 | 2.47 | 2.34 |
| micro hand | 2.05 | 2.02 |
| w3c chain T_10000 (8000 `inc!`) | 3.48 | 2.44 |
| w3c chain H_10000 | 0.27 | 0.25 |
| w3 sq raw T_10000 | 4.20 | 3.10 |
| w3 sq expr T_10000 | 4.50 | 3.30 |
| w3 sq H_10000 | 0.89 | 0.91 |
| println T_1000 | 59.19 | 56.42 |
| println H_1000 | 9.80 | 9.48 |
| accessors T-dec 1000 | 8.53 | 7.68 |

Over the `<meta>` floor the chain went from ~1.43 s to ~0.42 s (8000
calls). What remains per call is mostly `cp_materialize_injection`,
whose `cp_expansion_location` makes the marked locations of every
expanded token (a chain re-expands the receiver each time), and the
parse of the expansion. `println!` and decorators evaluate loops over
tokens in their bodies, which these changes speed up only in their
interpolations.

Release builds (`--enable-checking=release`, `-O2`) of the branch base
`e086a38d8ff` and of these changes, `-fsyntax-only` on the benchmark
generator's workloads 3a-3c. Per call: slope between the two sizes
(9000 calls for `sq!`/`sqe!`, 7200 for the `inc!` chain, 200 for
`println!`); instructions from callgrind (exact), µs from user+sys
(median of 5 at a load average of ~8 from other builds, so ±10%):

| per call | base Kinsn | after Kinsn | base µs | after µs |
|---|---:|---:|---:|---:|
| hand-written `((x+k)*(x+k))` | 138 | 134 | 18 | 15 |
| `sq!(x+k)` (raw-token macro) | 282 | 156 | 40 | 25 |
| `sqe!(x+k)` (expression macro) | 303 | 176 | 47 | 29 |
| hand-written `((e) + 1)` (one chain stage) | 46 | 46 | 5 | 5 |
| `.inc!()` (receiver macro, chain of 8) | 208 | 91 | 29 | 21 |
| `std::println` | 5226 | 5229 | 1100-3100 (noise) | |
| `println!` (consteval string processing) | 52671 | 52573 | 10800 | 10600 |

Whole TU (G instructions, base / after): `sq!` ×10000 4.96 / 3.67,
`sqe!` ×10000 5.17 / 3.87, `inc!` ×8000 3.80 / 2.83, `println!` ×300
20.56 / 20.47; `#include <meta>` alone is ~2.0. Over the hand-written
code a receiver-macro call went from ~162K to ~45K instructions; ~36K of
what is left is `cp_materialize_injection`. `println!` is unchanged
(its cost is the evaluation of its loops; see `std::meta::native_call`).

## Decorators on the open entity

Branch `open-entity` on `cf2879792a2` (= mainline), design "level A" of
the project owner (2026-12-02). **This section replaces the prototype
sections above** (X2 rounds 1 and 2, decorated function templates as
template code §1, structured results §5 to §7, the integration-6 and
annotate-extras bullets on prototypes, "No void decorators" §1 and §7);
where they disagree, this section is current. Tests: `g++.dg/decorators/`
(every test ported, see "Tests" below), new `open-entity-*.C`.

### The model

- **No prototypes.** A decorated declaration is parsed once, as written;
  its decorators run on the **real entity while it is still open**, and
  every operation takes effect at once:

  | Entity | When the decorators run | Where |
  |---|---|---|
  | class (namespace, class, block scope; explicit specialization) | at the closing `}` of the member-specification, before `finish_struct` (no layout; member function bodies, NSDMIs and default arguments not parsed yet) | `cp_decorated_class_closing`, called in `cp_parser_class_specifier` |
  | class template, decorator before the template-head | the same, on the template (the pattern is open; add_members adds template code) | same |
  | class template, decorator after the template-head | on each specialization while it is instantiated, after its members were made, before `finish_struct_1` | `cp_decorated_class_open`, called in `instantiate_class_template` |
  | function definition (namespace or block scope, also out-of-class member definitions) | after `start_function`, before the body is parsed; evaluated after `push_to_top_level` | `cp_decorated_function_open`, hook in `cp_parser_function_definition_from_specifiers_and_declarator` |
  | function declaration (namespace, block scope) | after the init-declarator | hook at the end of `cp_parser_init_declarator` |
  | variable (namespace, block scope) | after `start_decl`, **before the initializer is parsed** (branch `set-body`; the initializer is scanned for `initializer_tokens_of` and may be replaced by `set_initializer`) | hook before "Parse the initializer" in `cp_parser_init_declarator` |
  | static data member initialized in its class, static data member template | as a variable, before the initializer (branch `set-init-2`) | `cp_parser_static_member_initializer`; `cp_parser_init_declarator` with `member_p` |
  | member (function, data member, alias, member template) | after the member-declaration (a member function's body waits for the class anyway) | fallback in `cp_parser_decorated_declaration_1` |
  | alias, class that is only declared, anything else | after the declaration, on what it added to its scope | fallback (`cp_decorated_mark` / `cp_decorated_new_entity`) |
  | function / variable template, decorator after the template-head | on each specialization when it is first used (selected by overload resolution, named, address taken, explicitly instantiated), once per TU, for effects only | `cp_decorated_spec_used` (call.cc, class.cc, pt.cc hooks) |

  The reflection passed is the entity itself (`cp_decorated_target`: the
  class type for its implicit typedef, the TEMPLATE_DECL for the pattern
  of a template being declared).

- **How the decorators find their entity.** `cp_parser_decorated_declaration_1`
  fills a `decorator_pending` (decorators, location, scope kind, first
  token and lexer, the class-key of a class-specifier found by the lexical
  scan `cp_decorated_class_key`, the length of the fin queue) and points
  `decorator_pending_decl` at it. The first place that applies takes it
  (`cp_decorated_take`): the class-specifier whose class-key is that token
  (taken after the `{`, when the class-head is committed), else a
  function definition or an init-declarator outside a class, not in an
  uncommitted tentative parse. Lambdas, class-specifiers that did not take
  it and function bodies clear `decorator_pending_decl` while they are
  parsed, so a declaration inside them never takes the decorators of the
  enclosing declaration. If nothing took them, the fallback runs them on
  the entity the declaration added to its scope (for a class: the members
  put in front of TYPE_FIELDS and the TYPE_DECLs appended at its end).
  Nested decorated declarations save and restore the pointer.

- **Running** (`cp_decorators_run`): decorator macros are expanded first
  on the open entity (their attributes are applied with
  `cplus_decl_attributes`, their `queue_injection` calls become
  operations), then every metafunction decorator is called
  (`cp_metaclass_apply_ops`, mode 0) and its operations are applied at once
  (`cp_decorator_apply_open`). A decorator that fails stops the
  decorators of that declaration; what earlier decorators did stays.

### Operations

`std::meta::decorator_result` lost `redefine`, the `token_sequence` result
shorthand and `std::meta::when` (field `timing`; kind 1 is now
"malformed"). A decorator must return `decorator_result`: anything else
(void, `token_sequence`, ...) is "a decorator must return
'std::meta::decorator_result', not 'T'". Metafunctions run by a result
(on_finalize, on_class_completing, ...) may also return void.

| Operation | Effect (`cp_decorator_apply_open`) |
|---|---|
| `keep()` | nothing |
| `add_members(ts)` | the class must be open (being defined): the tokens are parsed at once as member-declarations at the end of its member-specification (`cp_open_class_add_members`: with the parser at the closing brace, `cp_parser_metaclass_final`; during an instantiation, `cp_inject_into_class_instantiation`). Later decorators and queries see the members; decorators written on them run as they are parsed. Not a class: "'add_members' applies to the definition of a class"; complete: "class 'C' is already complete: 'add_members' after its work queue" |
| `define_outside(ts, ns)` | after the declaration (for a member: when the outermost class is complete), in the fin queue as before; also per specialization (since 2026-12-04 without `-fdecorator-eager-instantiation`) |
| `on_finalize(fn)` | after the declaration / outermost class, as before; a class's own run before its members' (inserted at `fin_at`) |
| `on_definition(fn)` | as before; per specialization it is on_finalize |
| `on_class_completing(fn)` | joins the **work queue** of the open class: from a decorator of a class definition (new: the class itself) or of a member (the enclosing class); elsewhere an error |
| `on_derived(fn)` | attached to the class (as before); runs in the first round of the work queue of every class derived later |
| `on_instantiation(fn)` | attached to the class template (decorator before the head); runs on each specialization **while it is open** (before: after completion), as a member of its work queue (mode 2: add_members allowed) |
| `queue_injection(cls, ts)` | in a decorator or a queue metafunction: add_members; after completion (on_finalize): "class 'C' is already complete: 'queue_injection' ..." |

### The work queue (`cp_class_work_queue`)

After the class's own decorators: the on_class_completing metafunctions
attached to it (members' decorators while the body was parsed, in
declaration order, then its own decorators, in order), and in the first
round the on_derived metafunctions of its bases (`cp_on_derived_collect`,
most basic first). A round takes everything attached to the class so far;
what is attached during a round (by those metafunctions, by decorators of
members they add) runs in the next round. At most 256 rounds
(`DECORATOR_QUEUE_ROUNDS`): then "the work queue of 'C' is not empty after
256 rounds" at the class, with a note per metafunction of the last round
(up to three) "'f' was attached again in the last round", and the class is
completed. Each round is ordered by attachment. Results of queue
metafunctions: as for decorators (mode 2). For a specialization the
queue runs inside `cp_decorated_class_open`, with what waits stored in
`decorated_spec_later` until `cp_decorated_class_instantiated` (after
`finish_struct_1`).

Order for a class C (`open-entity-queue-order.C`): member decorators as
the members are parsed; at `}` C's decorators (in the order written); the queue
(members' on_class_completing, C's, on_derived of bases; then later
rounds); completion; C's on_finalize; the members' on_finalize. For a
specialization: its members' decorators (declaration order), its own
decorators after the template-head, the on_instantiation metafunctions of
its template, the queue; completion; the operations that waited.

### Freeze

Once a class is complete (after its work queue) `add_members` and
`queue_injection (cls, ...)` on it are errors (before: on_finalize
reopened a complete class for member functions, static data members and
friends; `cp_decorated_add_members_now`, `cp_inject_into_class` are
gone). Consistency is checked only at completion: the normal diagnostics
of `finish_struct`.

### Queries on the open class

`members_of` and friends already worked on a class being defined
(P4380R1 §2.4, `TYPE_BEING_DEFINED`); `bases_of`, `subobjects_of` and
`has_inaccessible_bases` now do too (reflect.cc). Queries that need a
complete type (`size_of`, `alignment_of`, `offset_of`, `sizeof`) throw;
a decorator evaluation that fails to complete its open class does not
note a SFINAE completion failure (`note_failed_type_completion`), so there
is no -Wsfinae-incomplete warning when the class is completed.

### Declaration tokens

`declaration_tokens_of(e)` (kind 9) is the declaration of a decorated
entity as written after its decorators: while the decorators run, what has
been parsed (a class through its closing `}`, a function through its
declarator, a variable through its init-declarator); after the
declaration (on_finalize, later code) the whole declaration. For a
specialization of a decorated function or variable template, the template's
declaration as written after the decorators.

### Class templates and function templates

- **Per specialization** (after the head): the decorators are substituted
  with the specialization's arguments and run on the open specialization;
  `instantiate_class_template` sets up injection
  (`cp_begin_class_instantiation_injection`) when
  `cp_decorated_class_template_p` (decorators after the head, member
  decorators, on_instantiation of its template, or any on_derived), so
  add_members may name the template parameters. The per-instantiation
  prototype (`cp_metaclass_instantiate`, `metaclass_templates`,
  `cp_remap_proto_tokens`) and the decision between two paths
  (`cp_decorator_result_call_p`) are gone.
- **Members of class templates**: registered on the pattern as before;
  their decorators run on the members of each open specialization
  (`cp_run_template_member_decorators`), their on_class_completing
  metafunctions join its queue (before: run after completion, reopening
  it).
- **Explicit specializations** (`template <> @d struct P<int> { ... }`)
  are ordinary classes: their decorators run at their closing brace
  (`cp_parser_single_declaration`).
- **Function and variable templates after the head**: the transformed form
  is gone (it needed redefine). `cp_decorated_spec_used` runs the
  decorators on the specialization once; they may return keep,
  define_outside, on_finalize, on_definition (= on_finalize). The
  call.cc discard-and-re-resolve machinery, `cp_decorated_parse_ns`,
  `cp_decorated_parse_class`, `cp_decorated_specialize`,
  `cp_push_decorated_template_parms`, `decorated_reserved_names` and the
  error.cc name mapping are removed; the remaining hooks
  (`build_new_function_call`, `build_new_method_call`, operator
  expressions `decorated_operator_used`, address-of, variable templates,
  explicit instantiation) only call `cp_decorated_spec_used`.
- **Before the head**: the decorators run on the template (class: at its
  closing brace; function: before its body; variable: after its
  declaration), once.

### Removed machinery

Reserved scopes and prototypes (`cp_metaclass_push_reserved_namespace`,
`cp_metaclass_begin_reserved_class`, `cp_metaclass_make_prototype`,
`metaclass_hidden_next`, `metaclass_heads`, `metaclass_pending`,
`metaclass_proto_tokens`, `cp_parser_metaclass_class`, ...), the chain
(`cp_metaclass_chain`, `cp_parser_metaclass_stage`,
`cp_metaclass_chain_block`, `cp_metaclass_run`, `cp_metaclass_apply`,
`decorator_proto_depth`), variable neutering, deferred add_members token
insertion, annotation transfer over redefine (`cp_collect_annotations`,
`cp_transfer_annotations`, `decorator_annotations`, `decorator_removed`),
entity tokens of the prototype (X2, remapping of `b157e783446`). The
"annotations preserved over redefine" rule is moot: annotations are added
to and removed from the real entity.

### Decisions taken in the owner's absence (implementation, and where the brief was silent)

| Point | Choice |
|---|---|
| A declaration with several declarators | the first init-declarator gets the decorators (namespace, block scope); a member-declaration: the entity found by the fallback (class, function, alias, variable, in that order). **Replaced on branch `set-body`** (owner decision): an error |
| Variables | after the initializer (the type is deduced). **Changed on branch `set-body`** (owner decision): before the initializer, see "set_body and set_initializer" |
| Decorator macros | expanded at the time the decorators run, with the **open entity** as target (there is no prototype); now also allowed at block scope; still not after a template-head or in a templated entity; the attributes of an expansion are applied after the fact with `cplus_decl_attributes` |
| on_class_completing from a class's own decorator | allowed (queues on the class itself) |
| on_instantiation | runs while the specialization is open, in its work queue (mode 2) |
| Class-specifier recognition | lexical (`cp_decorated_class_key`): template-heads, a requires-clause, attributes and the keywords `export inline constexpr static extern thread_local typedef const volatile` before the class-key; then name, template arguments, `final`, then `:` or `{` |
| Unnamed and qualified classes, partial and explicit specializations | decorated like any class (the prototype-era restrictions are gone). **Partial specializations: now an error** ("Specializations of decorated templates") |
| Function decorators | evaluated after `push_to_top_level` inside `start_function`'s context; `has_definition` is true (the body is coming) |
| Round limit | 256 rounds per class; error at the class, notes for up to three metafunctions of the last round |
| Failure of one decorator | stops the remaining decorators of that declaration; earlier effects stay (no rollback) |
| Not found entity | "a decorator must be followed by a declaration" (not repeated after another error in the declaration); enumerations, namespaces, concepts: "decorators on X are not implemented yet" |

### Extension points (for remove, add_base, set_body, set_initializer)

- New `decorator_result` kinds: `cp_decorator_result_ops` (accepted kinds,
  fields; the `<meta>` constructors), then a case in
  `cp_decorator_apply_open` (open entity) and in `cp_metaclass_run_thens`
  (after completion: currently add_members/queue_injection are errors
  there; `remove` of a complete class's member should be an error the same
  way). Free functions like `std::meta::remove (r)` called during a
  decorator evaluation would rather be builtins evaluated with
  `cxx_decorator_evaluation` (as `annotate`, `cxx_eval_annotate`), acting
  on the open class directly.
- `remove (r)`: the open class is `current_class_type` at the closing
  brace (parser) or the specialization being instantiated (PARSER null);
  members are in TYPE_FIELDS (reversed while open, see `class_members_of`)
  and in the member-name lookup (`CLASSTYPE_MEMBER_VEC` is built at
  completion, but `get_member_slot` is used while open). A removed member
  function also lives in `unparsed_funs_with_definitions` (its saved body)
  and maybe in `decorator_class_complete` / the fin queue.
- `add_base`: the base-clause was processed by `xref_basetypes` at the
  class-head; adding a base to an open class would need to rebuild
  TYPE_BINFO before `finish_struct` (layout happens there).
- `set_body (f, tokens)`: function definitions: `cp_decorated_function_open`
  runs before the body is parsed: replace the tokens the parser is about to
  read (push a lexer for the new body in
  `cp_parser_function_definition_from_specifiers_and_declarator`, or skip
  the written body with `cp_parser_skip_function_definition`); member
  functions defined in the class: their body is in
  `DECL_PENDING_INLINE_INFO`, parsed by `cp_parser_late_parsing_for_member`
  after the class is complete, so it can be swapped while the class is
  open; a declared-only function would get a definition. For
  specializations of function templates, `cp_decorated_spec_used` runs
  before the body is instantiated.
- `set_initializer (v, tokens)`: variables are decorated after
  `cp_finish_decl` (`cp_parser_init_declarator`); a hook before the
  initializer is parsed (after `start_decl`) would be needed, or
  re-running `cp_finish_decl`. NSDMIs of an open class are in
  `unparsed_nsdmis` until completion.

### Tests

All tests in `g++.dg/decorators/` were ported (three batches). Tests that
replaced a class body, erased or renamed entities, declared several
things instead, or changed a function's body or signature or a variable's
initializer are kept unchanged in `<test>-needs-<op>.C` (or skipped in
place) with `dg-skip-if "needs std::meta::<op> (open-entity)"`; the list is
in KNOWN_ISSUES (open-entity section). `reserved-scopes.C` was removed.
New: `open-entity-class.C`, `open-entity-added-decorated.C`,
`open-entity-queue-order.C`, `open-entity-queue-limit.C`,
`open-entity-frozen.C`, `open-entity-spec.C`, `open-entity-function.C`.

## add_base: adding bases to an open class

Branch `add-base` on `cf2879792a2`. A class is open between its `{` and
its completion; today it can be changed from a consteval block in its body
and from on_class_completing / on_derived metafunctions. `add_base`
appends a direct base to it. Tests: `token-injection/add-base-*.C` (basic,
access, virtual, polymorphic, init, init-neg, neg, template, on-derived,
more).

### API (`<meta>`, with `-ftoken-injection`)

```cpp
namespace std::meta {
  enum class access_kind { public_, protected_, private_ };
  struct base_options {
    access_kind access = access_kind::public_;
    bool is_virtual = false;
  };
  consteval info define_base(info type, base_options = {});
  consteval info add_base(info cls, info base, token_sequence init = {});
}
```

- `define_base` makes a base description (like `data_member_spec`): a
  value, not attached to a class. `==` compares type, access and
  virtualness; `display_string_of` gives `<base description of B>`. No
  other query takes it (`type_of` throws "reflection does not have a
  type").
- `add_base(cls, base, init)`: `base` is a description or a class type
  (public, non-virtual, also for a class-key `class`). It returns the
  reflection of the new direct base relationship, the element `bases_of`
  yields for it.
- The names follow `<meta>`: the enumerators are spelled like
  `class_key { class_, struct_, union_ }` (the keywords cannot be used);
  `base_options` mirrors `data_member_options` (plain members with
  defaults, designated initializers).
- Builtins `__builtin_define_base (info, int access, bool virtual)` and
  `__builtin_add_base (info cls, info base, info tokens)`
  (`CP_BUILT_IN_DEFINE_BASE`, `CP_BUILT_IN_ADD_BASE`; `decl.cc`,
  evaluation in `constexpr.cc`: `cxx_eval_define_base`,
  `cxx_eval_add_base`). Errors are hard errors at the user's call
  (`cx_user_call_location`), as for queue_injection and annotate.

### Checks (`cxx_eval_add_base`)

Where queue_injection is allowed (`ctx->global->consteval_block`: a
consteval block, a decorator or a metafunction it attaches, a macro);
never in a speculative evaluation. `cls` must be a class, not a union,
being defined (`TYPE_BEING_DEFINED`, binfo made) and not complete:
"cannot add a base to 'X': class is already complete" (also from a
member function body, parsed after completion) / "... class is not being
defined" (only declared). The base: a class type (typedefs and cv are
stripped), not the class itself, complete (`complete_type_or_maybe_complain`
instantiates a template specialization), not an anonymous struct, not
final, not already a direct base ("duplicate base type 'B' invalid",
whether written in the base-clause or added). The initializer is empty or
starts with `(` or `{`.

### How a base is appended (`cp_append_base`, `decl.cc`)

`xref_basetypes` has built the binfo of the class from the base-clause
before the member-specification. Rebuilding it with `xref_basetypes` on
the longer list would replace every base binfo, and the binfos of the
existing bases may already be referenced (`bases_of` results in constants,
`BASELINK`s of lookups done in earlier member declarations). So the
existing binfos are kept:

- a new binfo for the class with one more slot (the embedded base vector
  of a `TREE_BINFO` cannot grow): the header of the old one copied, the
  old base binfos pushed, the accesses vector rebuilt with the new access
  and the annotation slots of written bases moved by one (annotations of
  base I are at N + I);
- `BINFO_INHERITANCE_CHAIN` of direct and virtual bases that pointed to
  the old binfo is redirected, `TYPE_BINFO` of every variant updated;
- the new base is copied with `copy_binfo` after the last binfo of the
  inheritance graph order chain, after reserving room in
  `CLASSTYPE_VBASECLASSES`, so the chain and the virtual base order are
  what `xref_basetypes` would have built for the full list;
- the flags `xref_basetypes` sets from a base-clause: non-layout-POD,
  non-aggregate (non-public, virtual, any virtual base, before C++17),
  `TYPE_HAS_NEW_OPERATOR` and friends, diamond (also when a virtual base
  of the new base was already there), repeated base;
  `-Wmultiple-inheritance`, `-Wvirtual-inheritance`.

Everything else is computed at completion from the binfo as for a written
base: layout and empty bases, vtables and primary bases, overriding
(`check_methods` runs then, so a member function declared before the
addition, also with `override`, overrides a virtual function of the added
base), `TYPE_POLYMORPHIC_P`, abstractness, the implicit special members,
inherited constructors (`using B::B;` after the addition: `B` is found
through the base), "direct base inaccessible due to ambiguity".

Name lookup into the class walks the binfo, so later member declarations
and everything parsed at completion (member function bodies, NSDMIs,
default arguments, noexcept-specifiers) see the base. Members declared
before the addition keep what their lookups found (`add-base-basic.C`:
`type before;` is `::type`, `type after;` the base's).

`bases_of` (`eval_bases_of`) accepts a class being defined with
`-ftoken-injection`, as `members_of` does, and sees the bases so far.

### Base initializers

Mem-initializer lists of constructors are parsed with the function body
(at completion for in-class definitions). `cp_note_added_base_init`
records `(base type, tokens)` for the class (`added_base_inits`, keyed by
the class). `emit_mem_initializers` (after the delegating-constructor
return) calls `cp_add_base_mem_initializers` (`parser.cc`): for a
**user-provided** constructor, each added base with an initializer that
the list does not name (a `TREE_BINFO` purpose of that type) gets a
mem-initializer `binfo, init`, where `init` is parsed from the tokens by
`cp_parse_base_initializer` with a parser of its own, as
`cp_parser_mem_initializer` parses what follows the mem-initializer-id
(braced list or parenthesized expression list, `in_base_initializer` set,
nothing may follow). The tokens are parsed once per constructor, in its
scope (members, and parameters of that constructor). In a class template
specialization the names of the template parameters are bound to the
arguments (partial specializations included), as in tokens a consteval
block injects (M6). `sort_mem_initializers` then orders by bases, so the
construction order is that of the bases.

Decision (implementation, brief: "pick the simplest sound behaviour"):
only user-provided constructors use the initializer. An implicit or
defaulted default constructor would default-initialize the base, and its
properties (deleted, trivial, constexpr, noexcept) are computed from that
by `synthesized_method_walk`; applying the initializer there would make
them wrong (a trivial default constructor would not run it at all).
Likewise constructors inherited from another base. So at completion
(`cp_check_added_base_inits`, end of `finish_struct_1`): a class with an
added base with an initializer and an implicit default constructor
(`CLASSTYPE_LAZY_DEFAULT_CTOR` or an artificial one), a defaulted one, or
a constructor inherited from a different base is an error ("implicit
default constructor of 'S' does not use the initializer of the base 'B'
added by 'add_base'", note "declare a user-provided default constructor,
or a deleted one"). Deleted constructors are fine; copy and move
constructors copy the base as usual; constructors inherited from the
base itself initialize it themselves. Without an initializer nothing
changes (the base is default-initialized where not named).

### Decorators: on_derived

`cp_decorated_class_closing` collects the on_derived metafunctions of the
bases after the members' on_class_completing ones, so a base added in the
body or by an on_class_completing metafunction runs its on_derived
metafunctions like a written one. The collection is now repeated until
nothing new is found, so a base added by an on_derived metafunction runs
its own (each metafunction still once per class).

### Class templates

A member consteval block of a class template runs per specialization
(M6), during `instantiate_class_template`, while the specialization is
being defined: `add_base` changes only that specialization, and the base
may depend on the arguments (`add_base(^^Box, ^^Extra)`,
`if (is_polymorphic_type(^^T)) add_base(...)`). Members of the template
are checked at its definition, where the base does not exist: they name
its members as members of a dependent base, through `this->` or a
qualified name. For that, a class template with a member consteval block
counts as having a dependent base (`cp_note_class_with_consteval_block`
in `cp_parser_consteval_block`, `any_dependent_bases_p`), so `this->e`
waits for the instantiation instead of "has no member named 'e'". Members
the block injects are parsed per specialization and see the base
unqualified.

### Base descriptions in the compiler

`REFLECT_BASE_SPEC` (`cp-tree.h`), handle a `TREE_VEC` of three:
`BASE_SPEC_TYPE` (main variant), `BASE_SPEC_ACCESS` (`access_*_node`),
`BASE_SPEC_VIRTUAL` (boolean node). Added next to `REFLECT_DECL_SPEC`
where that one is special: `compare_reflections`, `display_string_of`,
`%E`, mangling (`sorry`), visibility (TU-local), the template argument
hash (the type), `tsubst_expr` (unchanged), `value_dependent_expression_p`
(never).
## set_body and set_initializer

Branch `set-body` on `open-entity` (`c501db1d360`). Two operations on the
open entity (see "Extension points" above), `is_open`,
`initializer_tokens_of`, decorators of variables before their
initializer, and one entity per decorated declaration (owner decisions
of 2026-12-02). Tests: `g++.dg/decorators/set-body-*.C`,
`set-initializer.C`, `neg-several-declarators.C`, and the ported tests
listed under "Tests" below.

### What exists (`<meta>`, all `consteval`)

| Function | Effect |
|---|---|
| `void set_body(info f, token_sequence body)` | the body of the function `f`, not parsed yet, is `body`: a compound-statement `{ ... }`, a function-try-block `try { ... } catch ...`, or for a constructor either of them preceded by a ctor-initializer `: a(1), B{2}`. The tokens are parsed where the written body would have been (same scope, same parameters, `auto` deduced from them) |
| `void set_initializer(info v, token_sequence init)` | the initializer of `v`, not parsed yet, is `init` as written after a declarator: `= e`, `{ ... }`, `( ... )` (not for a data member); the empty sequence removes it (or adds none) |
| `bool is_open(info r)` | a class being defined and not complete; a function whose body can still be set (below); a variable whose decorators run (or a variable template specialization not instantiated); a non-static data member of a class being defined (branch `set-init-2`: also of a class template specialization being instantiated; a function parameter whose default argument can still be set) |
| `token_sequence initializer_tokens_of(info v)` (with `-ftoken-reflections`) | a variable's or data member's initializer as written after the declarator (`= e` with the `=`, `{ ... }`, `( ... )`), what `set_initializer` takes, so `set_initializer(v, initializer_tokens_of(v))` changes nothing; empty when there is none; after a `set_initializer` the new one. Throws for other entities and when the tokens are not recorded. Branch `set-init-2`: also static data members initialized in their class, members of specializations (the template's tokens) and function parameters (`= e`) |

`set_body` and `set_initializer` are builtins (`__builtin_set_body`,
`__builtin_set_initializer`, `cxx_eval_set_body` in `constexpr.cc`) and
act at the call, like `annotate`: allowed in a decorator, a consteval
block, a queue metafunction (`on_class_completing`, ...) or a macro
(`consteval_block` set), not in other constant evaluations ("not
evaluated from 'consteval' block, decorator or macro"). `is_open` and
`__initializer_tokens` are metafunctions (`metafns.gperf`, `metafns.h`
regenerated with the gperf 3.1 command line in its header).

The old body is `body_tokens_of(function_body_of(f))` (the existing
X1 functions; there is no `body_tokens_of(f)` overload). The wrap idiom:

    consteval decorator_result logged(info f) {
      auto old = body_tokens_of(function_body_of(f));
      set_body(f, ^^{ { log(); \tokens(old) } });
      return keep();
    }

### Per entity kind

| Function | `set_body` | How (`cp_set_body_kind`) |
|---|---|---|
| definition at namespace scope, out-of-class member definition, operator, conversion function, constructor, destructor; function template decorated before its template-head | while its decorators run | kind 1: `cp_parser_function_definition_from_specifiers_and_declarator` scans the body (`cp_parser_function_body_extent`, the token-caching of `cp_parser_save_member_function_body`, then rolled back) and notes its range for `function_body_of` before the decorators run (`open_fn_decl`, `open_fn_first/last`); `set_body` stores the tokens in `set_body_pending`; after the decorators the written body is skipped and the new tokens are parsed from a pushed lexer (`cp_parser_function_definition_after_declarator`, `cp_parser_require_end_of_injection`) |
| member function defined in its class (also static, operator, constructor, member of a class template pattern) | until its body is parsed at the end of the outermost class (decorators, consteval blocks in the class, `on_class_completing`) | kind 2: the tokens are materialized at the call and replace `DECL_PENDING_INLINE_INFO`; their range is noted for `function_body_of` |
| member function declared without a definition in a class being defined | idem | kind 3: as kind 2, and the function becomes an in-class definition (`DECL_PENDING_INLINE_P`, `DECL_INITIALIZED_IN_CLASS_P`, inline, comdat, queued in `unparsed_funs_with_definitions`). A later out-of-class definition is a redefinition |
| specialization of a template not instantiated yet: member of a class template specialization (member decorators run per specialization in `cp_decorated_class_open`), function template or member function template decorated after its template-head (`cp_decorated_spec_used`), any other specialization named in a consteval block | until it is instantiated | kind 4: stored in `set_body_pending`; `instantiate_body` calls `cp_set_body_instantiate`, which parses the tokens as the definition of the specialization (`start_preparsed_function`, `cp_parser_function_definition_after_declarator`) with a parser of its own, in a block scope where the template parameter names are bound to the arguments (`cp_bind_template_parms`, as for M6 lazy bodies). Needs a template definition (`DECL_SAVED_TREE` or pending tokens of the pattern) |
| declared only at namespace scope; `= delete`, `= default` (also implicit members); lambda call operators; a body already parsed or being parsed | error | |

| Variable | `set_initializer` |
|---|---|
| namespace or block scope (also `constexpr`, `auto`, a variable template decorated before its template-head: the pattern) | while its decorators run: `cp_parser_init_declarator` runs them after `start_decl` and before the initializer (`cp_parser_initializer_extent`: parentheses, braces, or `= e` ended as an NSDMI is, `cp_parser_cache_defarg`; rolled back); a replacement skips the written tokens and parses the new ones from a pushed lexer; an empty sequence parses none (`DECL_INITIAL` reset) |
| variable template specialization at namespace scope (decorated after its template-head: `cp_decorated_spec_used` runs when it is named, before it is instantiated) | until instantiated: `instantiate_body` calls `cp_set_init_instantiate`, which parses the tokens with the template parameter names bound and passes the result to `cp_finish_decl` |
| non-static data member of a class being defined (not of a class template specialization) | until the class is complete: the tokens are materialized and become the `DEFERRED_PARSE` of the member (queued in `unparsed_nsdmis` if it had none, or if GCC had parsed a literal initializer early, `cp_parser_early_parsing_nsdmi`, which is parsed again); empty: `DECL_INITIAL` cleared and the member taken out of the queue |
| static data member with an in-class initializer | while its decorators run, before the initializer is parsed (branch `set-init-2`, see "set_initializer: static data members, specializations, default arguments" below) |
| function parameter (default argument) | branch `set-init-2` (below) |
| member of a class template specialization | branch `set-init-2` (below) |

### Diagnostics

- The new tokens are a buffer of injected tokens (`cp_materialize_injection`)
  whose `injected_buffer::set_what` is 1 or 2; the injection context
  prints "body set here" / "initializer set here" at the `set_body` /
  `set_initializer` call instead of "in token sequence injected here"
  (`next_token_injection_site` reports a kind instead of the at_runtime
  flag).
- At the call: "'set_body' applies to a function", "'set_initializer'
  applies to a variable or a non-static data member", "the body of 'f' has
  already been parsed" (note "'f' defined here"), "the initializer of 'v'
  has already been parsed", "the default member initializer of 'S::m' has
  already been parsed (its class is complete)", "'f' is defined as
  deleted/defaulted", "'f' has no definition whose body is still to be
  parsed" (note on what set_body needs), "the body given to 'set_body'
  must begin with '{', 'try' or a ctor-initializer", "the initializer
  given to 'set_initializer' must begin with '=', '(' or '{'",
  "'set_initializer' on a function parameter (a default argument) is not
  supported", "... on a member of a class template specialization is not
  supported", "'v' is not open: ...".
- Malformed tokens are diagnosed when they are parsed, with the note.

### Token reflections of what is not parsed

- `function_body_of` now works before the body is parsed: in-class bodies
  note their range when they are cached (the "not parsed at this point"
  error of `has-definition.C` is gone), a definition whose decorators run
  notes the scanned range, `set_body` notes the new tokens (kinds 2, 3) or
  `token_reflection_of` reads `set_body_pending` (kinds 1, 4). A
  ctor-initializer in such a range has no recorded mem-initializer-list,
  so `body_tokens_of` finds the compound-statement lexically
  (`cp_body_compound_start`: at bracket depth 0, the `{` after `)`, `}` or
  `...`). `member_initializers_of` is empty until the body is parsed.
- `initializer_tokens_of`: `cp_parser_init_declarator` notes the range of
  every variable's initializer (with `-ftoken-reflections`; an empty range
  when `set_initializer` removed it); token kind 11 is the range with the
  `=`; data members use the NSDMI range X1 already notes.
- Two decorators that wrap compose: the second reads the body set by the
  first (`@a @b f`: `a` runs first, `b`'s tokens contain `a`'s).

### Constructors

A new body without a ctor-initializer keeps the written one
(`cp_keep_ctor_initializer`): the tokens from the `:` to the
compound-statement of the body that would be parsed (the pending
replacement, the scanned body, the cached in-class body or, for a
specialization, the template's mem-initializer-list from the token
reflection tables, so only with `-ftoken-reflections`) are put in front of
the new compound-statement (after `try` for a function-try-block). A new
body with a ctor-initializer replaces both.

### Variables: decorators before the initializer

Owner decision (confirmed 2026-12-02). Consequences: inside a variable's
decorators `type_of(v)` of an `auto` variable throws "the type of the
variable is not deduced yet (its initializer has not been parsed)"
(`eval_type_of`); `declaration_tokens_of(v)` is the declaration through
the declarator (no initializer); a decorator cannot read the variable's
value. The fallback for members is unchanged; static data members
initialized in their class run before their initializer since branch
`set-init-2` (below).

### One entity per decorated declaration

Owner decision: a decorated simple-declaration or member-declaration with
a second declarator is an error at the second declarator, "a decorated
declaration must declare a single entity; split it into separate
declarations" (`decorated_decl_first`, the first token of the decorated
declaration, compared in `cp_parser_simple_declaration` and
`cp_parser_member_declaration`). `@d struct S { } s;` (one declarator)
stays valid. Replaces KNOWN_ISSUES 324.

### Reflections are not odr-uses

`instantiate_cx_fn_r` (the P0859 walk that instantiates constexpr functions
named by an expression before it is evaluated) no longer walks into a
`REFLECT_EXPR`: the operand of `^^` is unevaluated. Before, the call of a
decorator `d(^^f<int>)` instantiated the constexpr specialization it was
about to change.

### Decisions taken where the brief was silent

| Point | Choice |
|---|---|
| Shape of `base_options` | `access_kind access = access_kind::public_; bool is_virtual = false;`, a new `enum class access_kind { public_, protected_, private_ }` |
| Errors | hard errors at the call, not `meta::exception` (as queue_injection) |
| Return of `add_base` | the `REFLECT_BASE` of the new direct base (equal to `bases_of(cls)[n]`) |
| Old binfo | replaced, existing base binfos kept (see above) |
| Initializer | user-provided constructors only; implicit/defaulted default constructor or constructors inherited from another base: error at completion |
| Template parameters in the initializer | bound by name in specializations, as in M6 injections |
| on_derived of bases added by on_derived | run (collection repeated) |
| Class templates | a member consteval block makes the template behave as if it had a dependent base |
| Queries on a description | only `==` and `display_string_of` |

KNOWN_ISSUES 323-330.

## set_initializer: static data members, specializations, default arguments

Branch `set-init-2` on `083f23b5837`. Closes the three gaps "set_body and
set_initializer" left (KNOWN_ISSUES 363). Tests:
`g++.dg/decorators/set-initializer-static.C`, `set-initializer-spec.C`,
`set-default-argument.C`, `set-initializer-neg2.C`.

### Static data members initialized in their class

`@d static constexpr int n = 42;`, `static inline std::string s = "x";`,
`static const int k = 1;`, `static constexpr auto a = 1;`, also with `{ }`:
the decorators run like those of a namespace-scope variable, after
`start_initialized_static_member` and before the initializer is parsed
(`cp_parser_static_member_initializer`, called from both static branches
of `cp_parser_member_declaration`; it takes the decorators that wait for
the member-declaration, `cp_decorated_take_member`). The initializer is
scanned (`cp_parser_initializer_extent`) for `initializer_tokens_of`; a
replacement is parsed from a pushed lexer (`= e` or `{ ... }`: `( ... )`
is "must begin with '=' or '{'", the member-declarator has a
brace-or-equal-initializer); the empty sequence removes it
(`DECL_INITIALIZED_IN_CLASS_P` cleared, `finish_static_data_member_decl`
without initializer; a `constexpr` member is then "'constexpr' static data
member 'S::b' must have an initializer" with the note "initializer set
here"; an `auto` one gets the usual "has no initializer" and the note).
Afterwards the member is parsed: a consteval block later in the class, an
`on_class_completing` metafunction or later code get "the initializer of
'S::n' has already been parsed" with the note "'S::n' declared here" (a
`constexpr` member may be used as a constant later in the class body, so
the initializer is not kept unparsed). Static data member templates in a
class (`@d template <class U> static constexpr U v = 4;`, parsed by
`cp_parser_init_declarator` with `member_p`) take their decorators the same
way, before the initializer.

The in-class initializer of every static data member (decorated or not,
also in a class template) is now recorded for `initializer_tokens_of`
(KNOWN_ISSUES 368 resolved).

### Members of class template specializations

The decorators of a member of a class template run per specialization
while it is instantiated (`cp_decorated_class_open`). There:

| Member | `set_initializer` |
|---|---|
| non-static data member | while the specialization is being instantiated (`TYPE_BEING_DEFINED`, before `finish_struct_1`; `cp_spec_field_open_p`): the tokens are stored in `set_init_pending`, `DECL_INITIAL` of the member becomes `void_node` (the mark `tsubst_decl` uses for an NSDMI not instantiated yet; `retrofit_lang_decl` when the template had none) or null for the empty sequence, so `finish_struct_1` computes the class properties from the new state. `maybe_instantiate_nsdmi_init` parses them (`cp_set_nsdmi_instantiate`) instead of substituting the template's NSDMI: own parser, in the class scope with `this` (as set up for the substitution), a block scope binding the template parameter names to the arguments (of the most specialized partial specialization, as for add_base initializers), then `digest_nsdmi_init` |
| static data member (in-class or out-of-class initializer in the template) | until its initializer is instantiated, like a variable template specialization: `cp_var_spec_open_p` accepts class scope; `instantiate_body` calls `cp_set_init_instantiate` also for class-scope variables (no namespace pushed: the class is the current scope), `regenerate_decl_from_template` no longer substitutes the template's initializer when one was set (so a template initializer that is ill-formed for this specialization is not diagnosed) |
| specialization of a member variable template decorated after its template-head (`template <class U> @d static constexpr U v = 21;`, run by `cp_decorated_spec_used`) | same as the static data member |

`initializer_tokens_of` of such a member is the template's written
initializer (`token_refl_lookup` goes from the specialization to the
pattern), after `set_initializer` the new one. Several specializations
can get different initializers (a decorator testing
`template_arguments_of(parent_of(v))`).

### Default arguments

`set_initializer(p, init)` with `p = parameters_of(f)[i]`: `init` is
`= expr` ("the default argument given to 'set_initializer' must begin
with '='"); the empty sequence removes the default argument.
`initializer_tokens_of(p)` is the written one with its `=` (token kind 12:
the range `default_argument_of` uses, which begins after the `=`, from
one token earlier), empty when there is none, after `set_initializer` the
new one. `has_default_argument(p)` sees the current state.

| Function | How (`cp_defargs_open_kind`) |
|---|---|
| declared or defined outside a class (namespace or block scope, out-of-class member function definition, function template decorated before its template-head) | kind 1, while its decorators run. When decorators wait for the declaration (`cp_decorated_defer_defargs_p`: not a class-specifier, not a member-declaration, `default_arg_ok_p`), `cp_parser_parameter_declaration` saves each default argument as a `DEFERRED_PARSE` (`cp_parser_cache_defarg`) instead of parsing it. Before `start_decl` / `start_function`, `cp_decorated_strip_defargs` takes them out of the function declarator into `stripped_defargs`, so the declaration (and `duplicate_decls`) sees none. The decorators run with `open_defargs_fn` / `open_defargs` (one element per parameter); `set_initializer` materializes the tokens into a new `DEFERRED_PARSE` (or null) in that vector. Afterwards `cp_decorated_add_defargs` gives the function a new type with them (`cp_fntype_with_args`: as `change_return_type`, keeping attributes, exception specification, ref-qualifier; also the `TREE_TYPE` of the template) and parses them with `cp_parser_late_parsing_default_args`, which ends with `check_default_args` |
| member function declared in a class being defined (also static, constructor, member function template) | kind 2, until the class is complete (its decorators, a consteval block in the class, `on_class_completing`): the default arguments are `DEFERRED_PARSE` until the end of the outermost class anyway; `set_initializer` gives the function a new type with the new `DEFERRED_PARSE` (or none) for that parameter (`cp_fn_set_defarg`) and queues it in `unparsed_funs_with_default_args` if it was not |
| specialization (function template decorated after its template-head, member of a class template specialization) | error "'set_initializer' on a parameter of the specialization 'f' is not supported (its default arguments are those of its template)" with the note "declared here" |
| anything else (a function whose default arguments were parsed) | error "the default arguments of 'f' have already been parsed", note "'f' declared here" |

The rules are applied after the replacement: a parameter after one with
a default argument needs one (`check_default_args` at the end of
`cp_parser_late_parsing_default_args`, now followed by the note
"initializer set here" for each parameter whose default argument
`set_initializer` set or removed, `defarg_set_sites`); a default argument
for a parameter that has one from an earlier declaration is "default
argument given for parameter N of 'f'" at the decorated declaration (with
the note when it was set). Malformed tokens are diagnosed when they are
parsed, with the note (injection context). An explicit object parameter
cannot get one.

`is_open(p)`: the default argument of `p` can still be set (kind 1 or
2).

To let a decorator before the template-head of a function template name
its parameters, `parameters_of` of a function template gives the
parameters of its pattern with `-fmetaclass` (extension).

### Decisions taken where the brief was silent

| Point | Choice |
|---|---|
| Static data member without an in-class initializer | `inline` or `constexpr` (`@d static inline int x;`, also a static data member template): begun with `start_initialized_static_member` and decorated before the absent initializer (`cp_parser_static_member_initializer` with `written` false; `cp_parser_init_declarator` with `member_p` for templates), so `set_initializer` adds one and `initializer_tokens_of` is empty before; without one it is finished as before (`DECL_INITIALIZED_IN_CLASS_P` cleared). A non-inline `static int x;` (a declaration; its definition is outside the class) is decorated after its member-declaration and `set_initializer` says "'S::x' is not open: it is declared in its class without 'inline', so an initializer belongs to its definition outside the class (decorate that one)". A decorated out-of-class definition `@d int S::x;` is a namespace-scope init-declarator: decorated before its initializer, all three forms allowed (`open_var_in_class` false). Members of class templates (`@d static inline T y;`) work per specialization as other static data members |
| `( ... )` for a static data member initialized in its class | rejected (brace-or-equal-initializer only), as for NSDMIs; allowed for a static data member specialization (its definition may be out of class) |
| NSDMI of a specialization | settable while the specialization is being instantiated (the decorators of its members, its own, on_instantiation, its work queue); after `finish_struct_1` "already parsed (its class is complete)", though GCC instantiates it lazily |
| Static data member of a specialization | open until its initializer is instantiated (the rule of variable template specializations), not only while the class is instantiated |
| In-class member functions | default arguments settable until the class is complete (as NSDMIs and set_body of in-class bodies), not only during the function's own decorators |
| Written default arguments of a decorated declaration | not part of the declaration until its decorators ran: a redeclaration conflict that the decorator removes is not an error; the conflict diagnostic has no "previous specification" note |
| Parameters of a decorated function template | `parameters_of(template)` gives the pattern's parameters under `-fmetaclass` |
| Errors | hard errors at the call, as for the other open-entity operations |

KNOWN_ISSUES 363, 368 (resolved), 386-393.


## has_definition for every entity

Branch `set-init-2` (user decision 2026-12-02). `std::meta::has_definition`
(`<meta>`, with `-ftoken-injection`, implied by `-fmetaclass`; it does not
need `-ftoken-reflections`) answered only for functions and threw
otherwise. It is now `__builtin_token_query (6, r)` returning 1, 0 or -1
(`cp_has_definition`, parser.cc); `<meta>` throws "reflection does not
represent an entity that has a definition" for -1. Tests:
`g++.dg/decorators/has-definition-entities.C`,
`has-definition-together.C`; `token-reflections/has-definition.C` updated
(a variable no longer throws).

| Reflection of | `has_definition` |
|---|---|
| function, function template | as before: `DECL_INITIAL` (a body parsed, being parsed, or about to be parsed: a definition whose decorators run after `start_function`), deleted, defaulted, or an in-class body waiting (`DECL_PENDING_INLINE_P`); a specialization not instantiated: its template's |
| variable at namespace or block scope | not `DECL_EXTERNAL`, or initialized, or inline: `int g;` true, `extern int g;` false, `extern int g = 1;` true |
| static data member | inline (also `constexpr`, C++17) or defined outside the class (`!DECL_IN_AGGR_P`, the test `instantiate_decl` uses): `static int y;` false until `int S::y = 2;`, `static const int k = 1;` false, `static inline int x;` true |
| variable template, specialization of a variable template or of a static data member not instantiated yet | the pattern (most general template) |
| class, union | complete (`COMPLETE_TYPE_P`); **false while it is being defined** (in its member-specification, its decorators at the closing brace, its work queue), consistent with `is_complete_type`; an implicit instantiation not done yet: the most specialized partial specialization or the primary template is defined; an explicit specialization only declared: false |
| enumeration | complete and not opaque (`enum class E : int;` false until `{ ... }`) |
| class template | its primary pattern is defined |
| alias, alias template, namespace, namespace alias, concept, non-static data member, enumerator | true (always definitions) |
| anything else (types that are not classes or enumerations, values, objects, parameters, bases, annotations, data member descriptions) | -1: throws |

Inside the decorators of the declaration being decorated, the declaration
counts as seen so far: `@d int f() { ... }` true (`start_function` has
run), `@d int f();` false, `@d int v = 1;` true, `@d extern int x;` false,
`@d static inline int a;` true, `@d static int b;` false, a class at its
closing brace false.

The query reads state that changes while the translation unit is parsed,
so it marks the evaluation state-dependent (`cxx_constexpr_state_dependent`,
constexpr.cc): before, `static_assert(!has_definition(^^f)); void f() { }
static_assert(has_definition(^^f));` failed because the call of
`has_definition(^^f)` was cached.

The use case (`has-definition-together.C`): a class decorator that widens
`static int y;` to `static long y;` (remove + add_members). Without a
check, the out-of-class definition `int S::y = 2;` gets GCC's "conflicting
declaration 'int S::y'" at the definition, with the note "previous
declaration as 'long int S::y'" pointing into the decorator's token
sequence (the `\id(...)` token). With `if (!has_definition(m)) throw
"...the declaration and the definition must be together..."` the error is
given at the decorated class (an uncaught exception at the decorator), and
`static inline int y = 3;` is widened.

| Point (brief silent) | Choice |
|---|---|
| Class being defined | false until complete (like `is_complete_type`); member functions defined in the class are already true |
| Non-static data members, enumerators, concepts | true (their declarations are definitions) |
| Fundamental and other non-class types | throw (no definition to speak of) |

KNOWN_ISSUES 378.

## is_inline

Branch `set-init-2` (user decision 2026-12-02). `consteval bool
std::meta::is_inline(info)` (`<meta>`, with `-ftoken-injection`):
`__builtin_token_query (15, r)` (`cp_is_inline`, parser.cc). Test:
`g++.dg/decorators/is-inline.C`.

| Reflection of | `is_inline` | Bit used |
|---|---|---|
| function | inline function | `DECL_DECLARED_INLINE_P \|\| DECL_DELETED_FN` |
| variable, static data member | inline variable | `DECL_INLINE_VAR_P` (declared `inline`, or a `constexpr` static data member in C++17 and later) |
| function template, variable template | by the pattern (`DECL_TEMPLATE_RESULT`) | as above |
| namespace | inline namespace | `DECL_NAMESPACE_INLINE_P` |
| anything else (types, values, parameters, ...) | false | |

`DECL_DECLARED_INLINE_P` after GCC's own marking is set for: the `inline`
specifier, `constexpr` and `consteval` functions, functions (also friends
and lambda call operators) defined in their class, members defaulted in
their class, implicitly declared special members (`implicitly_declare_fn`),
a declared member function that `set_body` defines in its class;
specializations copy it from their template. Where it differs from the
standard ("inline function", [dcl.inline], [dcl.fct.def.delete]): none
found. A deleted function is implicitly inline; GCC sets the bit for
`= delete` in `cp_finish_decl`, after `grokfndecl` has set
`DECL_DELETED_FN`, so `|| DECL_DELETED_FN` only covers that interval
(and keeps the answer right if the marking changes). Inside decorators the answer is already known
(decorators run after the declarator: before a function's body, before a
variable's initializer).

| Point (brief silent) | Choice |
|---|---|
| Reflections that are not variables, functions or namespaces | false, as the neighbouring predicates (`is_deleted`, `is_defaulted`) |
| Placement | `<meta>` over `__builtin_token_query` (like `has_definition`), not a gperf metafunction |

KNOWN_ISSUES 379.

## std::meta::remove and std::meta::is_open

**Superseded** (branch `own-decorator`, "Who may change a declaration" at
the end): `remove` now removes only annotations, and only from a decorator
of the annotated entity; members and other declarations are changed with
the decorator results `replace` and `discard`. What follows describes the
member removal machinery, which `replace` and `discard` reuse
(`remove_class_member`, the late-parsing skip, the "was removed" checks).

Branch `meta-remove` on `cf2879792a2`. Tests:
`token-injection/remove-members.C`, `remove-visibility.C`,
`remove-template.C`, `remove-hook.C`, `remove-annotation.C`,
`remove-neg.C`, `remove-use-neg.C`.

`<meta>`: `consteval void remove(info r)` (`__builtin_meta_remove`,
`CP_BUILT_IN_META_REMOVE`) and `consteval bool is_open(info r)`
(`__builtin_meta_is_open`, `CP_BUILT_IN_META_IS_OPEN`; removed 2026-12-04,
`std::meta::is_open` goes through `cp_entity_open_p`), evaluated by
`cxx_eval_meta_remove` (constexpr.cc); the work is `cp_meta_remove` and
`cp_meta_is_open` in reflect.cc. Both mark the evaluation state-dependent
(the caller is not cached). `remove` is allowed where annotate is (a
consteval block, a decorator or hook metafunction, a macro), never in a
speculative evaluation; `is_open` anywhere.

### What can be removed

| `r` reflects | Result |
|---|---|
| an annotation (from `annotations_of`) | that annotation is removed from its entity (below) |
| a non-static or static data member, a member function (also a constructor, the destructor, an operator, a conversion function, a virtual function), a typedef or alias, a nested class or enumeration, a member function / class / alias / variable template, of a class that is being defined | removed from the class |
| an unscoped member enumeration | removed with its enumerators |
| a member of a complete class (also of a specialization) | error "cannot remove a member of a class that is already complete", note "'C' completed here" at the closing brace (the point of instantiation for a specialization) |
| a member removed before | error "'C::m' was already removed from 'C'", note "removed here" |
| a direct base relationship, a namespace, an enumerator, a value, the null reflection, a class that is not a member (also the class being defined itself), a member of an anonymous union | error |
| a nested class that is being defined | error "cannot remove 'C::N' while it is being defined" |
| a namespace-scope function, function template, variable, variable template or alias | removed only by its own decorators at its first declaration (branch `remove-2`, see "remove-2" at the end); otherwise an error |

"Being defined" is `TYPE_BEING_DEFINED && !COMPLETE_TYPE_P`: inside the
class body (consteval blocks; also from a nested class for the enclosing
class), in `on_class_completing` / `on_derived` metafunctions (they run
before the closing brace), in consteval blocks of a class template while a
specialization is instantiated (members declared before the block).
Hooks that run on a completed specialization (on_class_completing of
members of class templates, decorators after the template-head) get the
"already complete" error.

### How a member is removed (`remove_class_member`, reflect.cc)

- Unlinked from `TYPE_FIELDS` (variants made while the class is being
  defined that share the old head get the new one) and from
  `CLASSTYPE_DECL_LIST` (specializations).
- A function: removed from its overload set in `CLASSTYPE_MEMBER_VEC`
  (unsorted while the class is being defined; conversion functions after
  the marker; an empty slot is removed). The flags that
  `grok_special_member_properties` / `grok_op_properties` set for that
  name are cleared and recomputed from the functions left
  (`TYPE_HAS_USER_CONSTRUCTOR`, copy / default / list / constexpr
  constructor, copy assignment, conversion, operator new / delete), so the
  implicit members are declared again at completion: a removed copy
  constructor gives back the implicit default and copy constructors, a
  removed destructor makes the class trivially destructible, removing the
  last virtual function makes it non-polymorphic. Everything else
  (layout, vtables, aggregate, triviality) is computed at completion from
  what is left.
- Name lookup: `forget_class_binding` (name-lookup.cc) unlinks the
  bindings of the name in the active scopes of the class from
  `IDENTIFIER_BINDING` and `class_shadowed`. Class bindings are made
  lazily by `outer_binding`, so the next lookup sees the class as it is
  now (e.g. finds again a base member the removed one hid). The cached
  scope of the class (`previous_class_level`) is dropped unless active.
- A static data member: its dynamic initialization (`static_aggregates`,
  `tls_aggregates`) is dropped.
- Late parsing: `cp_parser_late_parse_class_members` skips removed members
  (`cp_removed_member_p`): their default arguments, noexcept-specifiers,
  NSDMIs, contracts and bodies are not parsed.
- Recorded in `removed_entities`: the declaration (for a template also its
  DECL_TEMPLATE_RESULT) -> the class and the location of the call of
  remove.

Changes are visible at once: `members_of` reads `TYPE_FIELDS`, qualified
lookup searches the class, unqualified lookup recomputes the bindings. A
later declaration of the same name (a member written after the block,
`queue_injection`, `add_members` from a hook) is an ordinary new member:
remove + add replaces a member (changes its type or signature).

### Deferred consistency check

Nothing is checked at the removal. A use of a removed member:

- a splice of a reflection formed before (`splice`, reflect.cc): in an
  NSDMI, a member function body, at namespace scope, in injected tokens
  (entity tokens become splices); a type entity token (`CPP_DECLTYPE` in
  `cp_materialize_injection`) is checked there;
- an odr-use reached any other way (`mark_used`: variables, functions)

is the error "'C::m' was removed from 'C'" with the note "removed here".
A spliced removed type gives the error and is still used as the type (no
follow-on errors). Names in late-parsed bodies and NSDMIs simply find
nothing; the ordinary lookup errors ("was not declared in this scope",
"is not a member of", "has no member named") get a note "'C::m' was
removed from 'C' here" (`cp_note_removed_name`: a member of that name
removed from the class looked in, or from a class being defined that
encloses the current scope). Queries on a reflection of a removed member
(`identifier_of`, `parent_of`, `type_of`, ...) still answer.

### Annotations

`remove(a)` removes exactly one annotation from the entity
`annotations_of` found it on, written or added by annotate. The chain
surgery is shared with deannotate (`remove_annotations_if`: the chain
after the last match is kept, the part before it copied, variants that
shared the chain updated); deannotate is `remove_annotations_if` with the
value comparison. Removing an annotation twice: "the annotation was
already removed" with a note.

Identification: the reflection holds the attribute TREE_LIST, but a
reflection passed as a call argument is unshared
(`unshare_expr_without_location`, generic walk_tree without the C++ hook:
it copies the TREE_LISTs and stops at a TARGET_EXPR), and one inlined from
a constexpr variable into a function body is copied completely
(`copy_fn`). So `eval_annotations_of` records, for each annotation it
reflects (keyed by the attribute's TREE_VALUE), the entities whose chain
held it (`annotation_owners`), and `remove_annotation` matches first by
identity (the same TREE_VALUE or the same value expression), then by value
(same type and value, as deannotate): among equal annotations of one
entity the first in `annotations_of` order goes; equal annotations on
several entities are an error ("cannot tell which entity this annotation
belongs to (equal annotations on several entities)"). Annotations of base
relationships are not recorded (not supported).

**deannotate was dropped from `<meta>`** (branch `remove-2`): `for (info a
: annotations_of(e)) if (/* value matches */) remove(a);` does the same.
The C++ function `cp_deannotate_entity` stays, with no caller left (the
open-entity pipeline no longer re-applies removals).

### is_open

True for a class that is being defined and not complete (the class
itself, an enclosing class from a nested class, at `on_class_completing`
time, a specialization while it is instantiated); false for complete
classes, other types and other entities. For a function or function
template: true while it is not defined (only declared, or its in-class
body not parsed yet; not deleted or defaulted), false once defined, for
builtins, implicitly declared members and removed members.

### Decisions (the brief was silent)

- `remove` of a member of an enclosing class from a nested class body is
  allowed (the outer class is still being defined).
- Removing an unscoped member enumeration removes its enumerators from
  the class scope too; an enumerator alone cannot be removed.
- A nested class cannot be removed while it is being defined; the class
  being defined itself is "not a member of a class".
- Queries on reflections of removed members keep working; only uses
  (splice, entity token, odr-use) are errors.
- Namespace-scope functions: done in `remove-2` (the binding table can
  now delete an entry; only at the first declaration, so no copy of the
  overload can exist yet).
- Annotations whose reflections were copied: matched by value, the first
  equal one in `annotations_of` order goes (above).
- A removed `static inline` member with a dynamic initializer is not
  initialized.

KNOWN_ISSUES 323-333.
| Constructor body without ctor-initializer | keeps the written ctor-initializer (with: replaces it) |
| Declared-only functions | supported for member functions of a class being defined (they become in-class definitions); not at namespace scope |
| Specializations | any specialization not instantiated, also outside decorators (a consteval block naming `f<int>`); requires the template's definition |
| Variable template specializations | `set_initializer` supported at namespace scope (static data member templates: not supported) |
| `type_of` of an undeduced `auto` variable | throws (rather than returning the placeholder) |
| Pending body queries | `function_body_of`/`body_tokens_of` see the newest body set; `is_open` stays true until the body is parsed |
| `set_body` twice | the last one wins |
| A data member initializer parsed early by GCC (`int x = 1;`) | parsed again at the end of the class after `set_initializer` |
| Parentheses for a data member | rejected at the call (an NSDMI cannot be parenthesized) |
| Builtin vs. result kind | free functions acting at once (no `decorator_result` kinds) |

### Tests

New: `set-body-wrap.C` (logged wrap at namespace scope, out of class, in
class, static member, operator; nested wraps), `set-body-replace.C` (auto
return type, function-try-block, declared-only member, consteval block and
`on_class_completing`, `is_open`), `set-body-ctor.C` (mem-initializers
kept and replaced, in class and out of class, function-try-block,
destructor), `set-body-templates.C` (class template member per
specialization, function template after and before the template-head,
member function template, per-type bodies), `set-body-errors.C` (every
error), `set-initializer.C` (variables `= e` / `{}` / `()` / removed /
added, constexpr, auto, block scope, variable template pattern, NSDMIs
replaced / added / removed / early-parsed, `initializer_tokens_of`),
`neg-several-declarators.C`.

Ported from `dg-skip-if "needs std::meta::set_body / set_initializer"`:
`ctor-member-bodies-set-body.C`, `exit-fn-template.C`,
`exit-logged-set-body.C`, `exit-member-template.C` (logged part),
`exit-var-template-set-initializer.C`, `fn-template-template-code-set-body.C`,
`integration-friend-macros.C`, `member-template-after-head-set-body.C`,
`merge6-member-forms-set-body.C`, `operator-templates.C` (set_body part),
`queue-injection-result-set-body.C` (the replaced function now has a
written definition), `scopes-set-body.C` (class replacement rewritten as
add_members + set_initializer). Still skipped, since they change a
signature (remove + define_outside): `exit-fn-template-fallback.C`,
`exit-fn-template-signature.C`, `exit-member-template-needs-remove.C`
(also a static data member template), `operator-templates-needs-remove.C`.
Changed: `class-head-extras.C` (two declarators after a decorated class),
`declaration-tokens.C` (a variable's tokens while its decorators run),
`token-reflections/has-definition.C` (in-class bodies are available).

## remove-2: namespace-scope remove, deannotate dropped, ported tests, decorator macro attributes

**Superseded** for the removal of declarations (branch `own-decorator`):
`remove (r)` of a function, variable or alias is an error that points to
`discard` / `replace`; the binding surgery (`cp_unbind_namespace_function`)
is used by them. The `*-remove.C` tests were rewritten as `*-replace.C`.

Branch `remove-2` on `6347b267d49`. Tests: `decorators/remove-function.C`,
`remove-function-neg.C`, `remove-annotation-value.C`,
`remove-annotation-neg.C`, `merge6-remove-annotation.C`, the 13 ported
`*-remove.C` tests (below), `decorator-macro-attr-{linkage,opt,layout,ctor}.C`.

### 1. remove of namespace-scope entities

Rule (owner, symmetric with class members): a namespace-scope function or
function template can be removed only while it is open in the sense of
first declaration, i.e. from its own decorators (decorator macros
included) at its first declaration, before anything else can have seen
it. Variables, variable templates and aliases follow the same rule (they
came almost for free; decision below).

| Case | Result |
|---|---|
| from the decorators of its own first declaration (function: before the body; declaration, variable, alias: right after it; template: decorator before the template-head) | removed |
| the same decorators, but an earlier declaration exists (`int f(int); @d int f(int x) { ... }`, `extern int v; @d int v = 1;`) | "cannot remove 'f': it was declared before this declaration", note "earlier declaration of 'f'" at the first declaration |
| anywhere else (a consteval block, another entity's decorator, on_finalize of f, a macro) | "cannot remove 'f' here: a namespace-scope function (variable, alias) can only be removed by its own decorators, at its first declaration" |
| a specialization (decorators after the template-head run on specializations) | "cannot remove 'f<int>': a template specialization cannot be removed" |
| a block-scope variable | "is not a member of a class and cannot be removed" (block-scope function declarations cannot be reflected at all) |
| an imported/exported binding (`BINDING_VECTOR`), a hidden type of the same name | "its binding cannot be undone" |

How "own decorators at its first declaration" is decided:
`cp_parser_decorated_declaration_1` takes a DECL_UID watermark
(`decorator_pending::uid_mark = allocate_decl_uid ()`) before the
declaration is parsed; `cp_decorators_run` points `decorators_running` at
its `decorator_pending` (saved and restored, nested declarations nest).
`cp_decorated_removable_p (ent)` (parser.cc): 0 unless the running
decorators are for `ent` (not class scope); 1 if `DECL_UID (ent) >
uid_mark` (the entity was created by this declaration); 2 otherwise
(duplicate_decls merged this declaration into an older entity, which
keeps its UID). The note's location comes from `first_decl_locs`
(reflect.cc), filled by `cp_note_redeclared` at the top of
`duplicate_decls` for namespace-scope functions, templates and variables
(the first call for an entity records its location before any merge
changes it).

What removal does (`remove_namespace_function`, reflect.cc;
`cp_unbind_namespace_function`, name-lookup.cc; `cp_forget_removed_decl`,
decl2.cc):
- The namespace binding: `named_decl_hash` now has a deleted marker
  (`HTAB_DELETED_ENTRY`): the entry is cleared when the entity was the
  only binding; otherwise it is unlinked from the overload set
  (`ovl_iterator::remove_node`, a singleton wrapper is unwrapped) or, when
  a type shares the name (stat hack), the slot keeps the type. All
  iterations over binding tables go through `hash_table` iterators, which
  skip deleted entries; GC marking skips them too.
- Also unlinked from the namespace level's `names` (debug info,
  -Wunused), `static_decls` and the `extern "C"` table (when it is the
  only entry).
- Function definitions: `cp_parser_function_definition_from_specifiers_and_declarator`
  sees the function removed after `cp_decorated_function_open` and sets
  `parser_drop_function_body`; `cp_parser_function_definition_after_declarator`
  then skips the body tokens (`cp_parser_skip_function_definition`), gives
  the function an empty body (no -Wreturn-type, parameters marked used),
  calls `finish_function` (template or not, abbreviated templates
  included) but not `expand_or_defer_fn`, and removes any cgraph node, so
  nothing is emitted and no "defined but not used" warning appears.
- Variables (decorated after their initializer): the dynamic
  initialization (`static_aggregates`, `tls_aggregates`), the entry in
  `pending_statics` and the varpool node are dropped: the removed
  variable is neither initialized nor emitted.
- Recorded in `removed_entities` with the namespace as owner: odr-uses
  (`mark_used`), splices and entity tokens of a reflection formed before
  give "'f' was removed" with "removed here"; failed unqualified and
  qualified lookups note "'f' was removed here" (`cp_note_removed_name`,
  also called from `qualified_name_lookup_error` for namespaces).
- A later declaration with the same name finds no binding and is a new
  entity (also with the same signature: no redeclaration of the removed
  one; same mangled name is fine, the old one has no symbol).

`function_body_of` in the decorators: before running a function's
decorators, `cp_decorated_note_body` skips the body in a tentative parse
and notes its tokens (X1, `-ftoken-reflections`), so
`body_tokens_of(function_body_of(f))` works there and the tokens can be
reused after `remove(f)`. The idiom "change a function's signature":

```cpp
consteval decorator_result widen(info f) {
  token_sequence body = body_tokens_of(function_body_of(f));
  remove(f);
  return define_outside(^^{ long \id(identifier_of(f))(long x) \tokens(body) });
}
@widen int twice(int x) { return 2 * x; }   // only long twice(long) exists
```

### 2. deannotate dropped

`std::meta::deannotate`, `__builtin_deannotate` and
`CP_BUILT_IN_DEANNOTATE` are removed; `cxx_eval_annotate` handles only
annotate. `cp_deannotate_entity` stays (no caller). Tests ported:
`deannotate-basic.C` -> `remove-annotation-value.C` (a local
`drop_value(e, v)` = remove each annotation with the same type and value;
new: equal annotations on several entities, only the entity's own go),
`deannotate-neg.C` -> `remove-annotation-neg.C`,
`merge6-deannotate-replace.C` -> `merge6-remove-annotation.C`.

### 3. Ported decorator tests

`basic`, `chain`, `decorator-result`, `decorator-result-templates`,
`exit-alias`, `exit-template`, `exit-value`, `exit-variable`,
`exit-void-order`, `neg-templates`, `nested-copy` (renamed
`<test>-needs-remove.C` -> `<test>-remove.C`), `exit-chain.C`,
`exit-interface.C`. Forms used: replacing a class body = remove the
members not wanted + add_members; a member's decorator replaces a static
member through its class's work queue (mark + on_class_completing);
aliases, variables and function/variable templates (decorator before the
head) = remove + define_outside; a class template's written members
(decorator before the head) = add_members of a consteval block that
removes them per specialization (members_of does not apply to a
template); X1 copies of a member-specification = remove everything +
add_members of the copied tokens (nested decorated classes run again).
Not ported: `basic`'s `@erase struct Gone { };` (a namespace-scope class
cannot be removed), `exit-variable`'s block-scope variable;
`class-head-extras-needs-remove.C` stays skipped (it drops the
declarators after a class, `struct W { } w_obj;`: the class decorators run
before `w_obj` exists). Still skipped, for set_body / set_initializer:
the 13 tests listed in KNOWN_ISSUES 323.

`note_failed_type_completion`: a decorator evaluation that asks for the
deduced return type of a member function of the open class (e.g. a
defaulted `operator<=>` added by add_members) is not noted, as for the
class itself (no -Wsfinae-incomplete at completion).

### 4. Attributes from decorator macros

Applied with `cplus_decl_attributes` on the open entity when its
decorators run (unchanged), except that for an open class `TYPE_FIELDS` is
hidden during the call, as if the attributes were in the class-head
(`handle_visibility_attribute` refuses a class with members: "'visibility'
attribute ignored because 'HC' is already defined").

| Attribute | Function | Variable | Class | Result |
|---|---|---|---|---|
| `[[gnu::visibility("hidden")]]`, `__attribute__((visibility("protected"/"default")))` | yes | yes | yes (members defined later follow) | works; class: fixed (TYPE_FIELDS) |
| `[[gnu::section]]` | yes | yes | - | works |
| `[[gnu::used]]` | yes | yes (applied after the varpool node exists; still emitted at -O2) | - | works |
| `[[gnu::weak]]` | yes | yes | - | works |
| `[[gnu::always_inline]]` (-O0), `[[gnu::noinline]]` (-O2) | yes | - | - | works |
| `[[gnu::abi_tag("x")]]` | yes (`_Z4t_fnB1xv`) | yes (`_Z5t_varB1x`) | - | works (the name is mangled later) |
| `[[gnu::packed]]`, `alignas(N)`, `[[gnu::aligned(N)]]` | - | alignas: yes | yes, before layout (`sizeof`/`alignof` checked, also a nested class) | works |
| `[[deprecated("...")]]` | yes | yes | yes | works (uses after the declaration warn) |
| `[[maybe_unused]]` | static function | namespace and block scope | - | works (no -Wunused) |
| `[[gnu::constructor]]`, `[[gnu::destructor]]` | yes | - | - | works |

`dllexport`/`dllimport`: nothing in the path is target-specific (the
attributes go through the ordinary attribute table and handlers); untested.
## Dumps: what metaprogramming did

Branch `dump-options` on `083f23b5837`. Macros and metafunctions make and
change code that `-E` never shows (they run after preprocessing). Three
facilities show it; all of them are for people (understanding,
debugging), and none promises text that compiles again.

| Facility | Option / name | File |
|---|---|---|
| expansion log | `-fdump-lang-injection` | `<base>.006l.injection` |
| final class definitions | `-fdump-lang-class-final` | `<base>.007l.class-final` |
| compile-time printing | `std::meta::pretty_string_of (ts)`, `std::meta::note_at (ts)` | diagnostics |

Both dumps are GCC lang dumps (`cp_register_dumps`), so `=stdout`,
`=file` and the naming rules of `-fdump-lang-*` apply (with
`-fsyntax-only` the driver names them `a-<file>.006l.injection`). They
need `-ftoken-injection` (or a flag that implies it). Each file starts with
a line `;; -fdump-lang-<name>, format 1`; the number changes if the format
changes incompatibly.

Complementary existing dumps: `-fdump-tree-original` shows function
bodies after every expansion has been parsed (what the injected tokens
became, as trees); `-fdump-lang-class` shows the layout of every class
(sizes, offsets, vtables), including members and bases that metaprogramming
added. `-fdump-lang-class-final` shows the same classes as source text.

### Expansion log (`-fdump-lang-injection`)

One record per event, in the order of the events. A record is a header
line and, if the event has tokens, the tokens formatted (below), one line
each, prefixed by `| `:

    <indent>#<n> <kind> <name>[ -> <target>] at <file>:<line>:<col>[ <extra>]
    <indent>  | <text>

- `<indent>` is two spaces per nesting level. An event while the tokens of
  an injection are parsed (an expansion inside an expansion, a macro call in
  queued tokens) is one level deeper than the event that made them; what
  the evaluation of a decorator, a hook or a macro does is one level
  deeper than its run. The record of a macro is written when its
  evaluation is done (it carries the expansion), so what the evaluation
  did (a `queue_injection`, a `native_call` ...) comes *before* the macro's
  record, one level deeper. The record of a decorator or hook run is
  written before the run.
- `<n>` counts the records of the translation unit from 1.
- `<name>` is the macro or the metafunction responsible, qualified: the
  macro (raw-token macros: the function; expression and operator macros:
  the name as called, with `<extra>` = `impl <implementation>`), the
  decorator, the hook metafunction, or for a builtin of `<meta>` the
  innermost function being evaluated outside namespace `std`
  (`<consteval-block>` for a consteval block itself). For `op:on_*` it
  is the metafunction attached.
- `<target>`: the entity the event acts on (the decorated entity, the class
  of `queue_injection (cls, ts)`, the namespace of a namespace injection or
  of `at_runtime`, the member removed ...); absent when there is none.
- The location is the trigger: the macro call (its name), the decorator,
  the call of the builtin.

| Kind | Event | Text |
|---|---|---|
| `macro:raw` | raw-token macro `m!(...)` | the expansion |
| `macro:receiver` | raw-token macro with a receiver `obj.m!(...)` | the expansion |
| `macro:expr` | expression macro (`macro_expr`), also at instantiation | the expansion |
| `macro:operator` | operator macro (`macro_expr` on an operator) | the expansion |
| `macro:variable` | token sequence variable `v!` | its tokens |
| `macro:decorator` | decorator macro, target the decorated entity | the expansion |
| `native_call` | `std::meta::native_call` that succeeded | the tokens it returned |
| `queue_injection` | the call (in a decorator it becomes add_members / define_outside) | the tokens |
| `immediate_injection` | the call (the tokens are parsed at once, nested records follow) | the tokens |
| `at_runtime` | the call, target the namespace | the statements |
| `annotate`, `deannotate` | the call, target the entity | `[[=value]]` |
| `remove` | the call, target the member (none for an annotation) | the declaration or `[[=value]]` |
| `add_base` | the call, target the class | `public Base`, `... initialized with (...)` |
| `set_body`, `set_initializer` | the call, target the function / variable | the new tokens |
| `decorator` | a metafunction decorator runs, target the entity | |
| `hook:on_class_completing`, `hook:on_derived` | a run of the work queue, `<extra>` = `round <r>` (from 1) | |
| `hook:on_instantiation` | a run on a specialization being instantiated | |
| `hook:on_finalize`, `hook:on_definition` | a run after the entity is complete / defined | |
| `op:keep`, `op:add_members`, `op:define_outside`, `op:on_finalize`, `op:on_class_completing`, `op:on_definition`, `op:on_derived`, `op:on_instantiation` | an operation of the returned `decorator_result`, one level below its run (the `queue_injection` calls of the evaluation have their own records) | the tokens of add_members / define_outside |

Example (`g++.dg/decorators/dump-injection-decorator.C`, file names
shortened):

    #10 decorator change -> D at t.C:57:1
      #11 annotate change -> D at t.C:27:12
        | [[=7]]
      #12 deannotate change -> D at t.C:28:14
        | [[=1]]
      #13 add_base change -> D at t.C:29:12
        | public Base
      #14 remove change -> D::y at t.C:32:14
        | int D::y
      #15 queue_injection change -> D at t.C:33:19
        | double q;
      #16 op:add_members change -> D at t.C:57:1
        | int z = 3 /*value*/;
      #17 op:define_outside change -> D at t.C:57:1
        | int outside () {
        |   return 1;
        | }
      #18 op:on_finalize fin -> D at t.C:57:1
      #19 op:on_class_completing check -> D at t.C:57:1
    #20 hook:on_class_completing check -> D at t.C:57:1 round 1
    #21 hook:on_derived derived_hook -> D at t.C:23:1 round 1
    #22 hook:on_finalize fin -> D at t.C:57:1

Nested macro expansions (`token-injection/dump-injection-macros.C`):

    #5 macro:raw answer at t.C:45:11
      | twice!(21)
      #6 macro:expr twice at t.C:27:46 impl twice_impl
        | (21) * 2

To grep: `grep -E '^ *#[0-9]+ macro:'` (every expansion),
`grep -E '^ *#[0-9]+ (decorator|hook:)'` (every run), `grep -E '^ *\|'`
(only tokens).

### The token formatter

`print_token_vec` (parser.cc), shared by the log, the class dump and
`pretty_string_of`; `display_string_of` is the same printer without line
breaks and marks (`print_token_seq`, unchanged):

- spaces as `display_string_of` puts them (where the source had one, and
  where two tokens would otherwise join);
- a `{` opens a block: a new line and two more spaces of indentation, the
  `}` on a line of its own; unless the `{` is inside parentheses or
  brackets, follows `=`, `,`, `(`, `[` or `return`, or is inside such a
  brace: then it is a braced list and stays on the line; an empty block is
  `{ }`;
- a line ends after `;` (not inside parentheses or a braced list), after a
  block's `}` (unless `;`, `,` or `)` follows), after `public:` and the
  other access labels;
- an entity token (`\(^^T)`, bound to an entity rather than looked up by
  name) is the qualified name of its entity followed by `/*entity*/`; a
  value token (`\(42)`, a class value) its value followed by `/*value*/`.
  In `display_string_of` they stay `^^T` and `42`.

A class body written as `struct S { int x; };` thus becomes three lines;
`T{1}` after a name is taken for a block (the formatter does not parse).

### Final class definitions (`-fdump-lang-class-final`)

For every class that metaprogramming touched (members added by
add_members, queue_injection, immediate_injection, a macro expansion or a
consteval block in the class, members removed, bases added, bodies or
initializers replaced, annotations added or removed), when it is complete
(`finish_struct`, and `instantiate_class_template` after
`finish_struct_1`), the definition as text:

- the head: `template<> ` for a specialization (explicit, or an implicit
  instantiation), `template<parameters> ` for a template pattern
  (decorator before the template-head), the class-key, the annotations as
  `[[=v]]` (the value displayed as for `display_string_of` of an
  annotation), the qualified name, `final`, the final base clause (access
  and `virtual` always written), and a comment for every base added:
  `// base B added by <metafunction> at <file>:<line>`;
- the members in their final order, with access labels where the access
  changes (computed from the members, not copied from the source): a
  member written in the class as written (its member-declaration; a macro
  call in it stays a macro call); a member that came from another buffer
  of tokens with `// added by <who> at <file>:<line>` (`<who>`: the
  decorator or hook whose add_members or queue_injection made it, the
  macro, or `<consteval-block>`; the location is where the injection was
  made: the decorator, the macro call, the queue_injection call); a removed
  member as `// removed by <who> at <file>:<line>: <declaration>` where it
  was; a replaced body or initializer in its new form with
  `// body set by ...` / `// initializer set by ...`;
- a member whose annotations changed: its written `[[=...]]` are left out
  of its tokens and the final list is put in front;
- an instantiated class has no tokens of its own: its members are printed
  by GCC's declaration printer (`void f();`), injected ones from their
  tokens; the same for any member without tokens; compiler-generated
  members (implicit special members, the injected-class-name) are not
  shown. Friends, `static_assert` and consteval blocks are not members and
  are not shown.

Example (`g++.dg/decorators/dump-class-final.C`):

    struct [[=7]] D : public Base {  // base Base added by change at t.C:21
      int x;
      // removed by change at t.C:24: int y;
      int get () const {
        return x;
      }  // added by make_getter at t.C:50
      int f () {
        return 7;
      }  // body set by rebody at t.C:31
      [[=2]] [[=5]] int m = 99;  // initializer set by reinit at t.C:38
      int n [[= 3]] = 4;
    private:
      int z = 3 /*value*/;  // added by change at t.C:47
      using base_t = Base /*entity*/;  // added by change at t.C:47
      double q;  // added by change at t.C:47
    };

    template<> struct Wrap<long int> {
      long int t;
      void f();
      int extra = 5;  // added by extra at t.C:69
    };

How it works: with the dump on, `cp_parser_member_declaration` brackets
each member-declaration (`dump_frames`, with the class being defined);
`finish_member_declaration` (`cp_dump_class_member`) records each member of
that class with the token range of its member-declaration: indices into the
pristine copy of the main buffer or of the injected buffer it starts in
(`main_pristine_tokens`, `injected_buffer::pristine`, made with the dump on
even without `-fproc-macro`), or a copy when it spans buffers. A member is
"added" when its buffer is not the buffer the class itself was defined in
(the discriminator of the class's location, see `cp_expansion_location`).
`injected_buffer::dump_by` says who made a buffer: the macro, the
`decorator_op::by` of an add_members operation, the caller of
queue_injection (`cp_dump_queue_by`, keyed by the token sequence) or of
immediate_injection. `remove`, `add_base`, `set_body`, `set_initializer`,
`annotate`, `deannotate` and the removal of an annotation note their
effect (`cp_dump_class_*`). The per-class data (`dump_classes`) is
GC-rooted and dropped when the class is complete.

### Compile-time printing

`<meta>`:

    consteval string_view pretty_string_of(token_sequence);  // the dump's formatter
    consteval void note_at(token_sequence t);                // note_at(t, pretty_string_of(t))

`display_string_of(token_sequence)` stays the single-line form. The
builtin is `__builtin_token_pretty (info)` (`CP_BUILT_IN_TOKEN_PRETTY`,
`cxx_eval_token_builtin`). `note_at (ts)` is the smallest addition to the
`error_at`/`warning_at`/`note_at` family: a note at the first token of
`ts` (where its tokens were written), with the text on several lines. To
print at the user's call instead:
`std::constexpr_print_str (pretty_string_of (ts))`.

### Cost

With the dumps off every hook is behind `cp_injection_dump_p` /
`cp_class_final_dump_p`, set once in `c_parse_file`;
`cp_parser_member_declaration` is a wrapper that tests the flag. The only
unconditional change: the `on_derived` items of the work queue are
`TREE_VEC`s of 4 instead of 3 elements (the fourth marks them for the
dump).

### Changes outside the C++ front end

`dumpfile.cc`: `FIRST_ME_AUTO_NUMBERED_DUMP` 6 -> 8 (two more lang dumps;
the tree dumps are numbered two higher, `008t.original`), and in
`dump_switch_p_1` a longer registered switch that matches wins, so that
`-fdump-lang-class-final` is not `-fdump-lang-class` with the option
`final` (which warned and enabled both).

### Decisions (the brief was silent)

| Point | Choice |
|---|---|
| Variables, variable templates, aliases at namespace scope | removable by the same rule (needed by the ported exit-alias and exit-variable; the unbinding is the same, variables also drop their initialization and varpool node) |
| Block-scope variables and function declarations | not removable |
| Template specializations | never removable (they are not bound in the namespace and may have been used) |
| A removed function's definition | finished with an empty body, not emitted; its decorators' define_outside / on_finalize still run (on_finalize sees the removed entity) |
| Lookup of a removed name | the ordinary error plus a note "'f' was removed here" |
| `function_body_of` in a function's decorators | made to work (the body is noted before the decorators run), so the old body can be reused |
| `cp_deannotate_entity` | kept although nothing calls it any more |
| Ported tests | renamed `-needs-remove` -> `-remove`; parts that need an unsupported removal dropped, with a comment |

KNOWN_ISSUES 410-420.
| Option names | `-fdump-lang-injection`, `-fdump-lang-class-final` (two dumps; the second name needed the longest-match rule) |
| Record layout | header `#n kind name -> target at loc extra`, tokens as `| ` lines; indentation for nesting (no depth field) |
| Kind names | `macro:*`, builtins by their `<meta>` name, `decorator`, `hook:<result>`, `op:<result>` |
| Metafunction of a builtin's record | the innermost user function being evaluated (a helper of the decorator, not the decorator), `<consteval-block>` for the block |
| Order for macros | the macro's record after its evaluation (it carries the expansion); what the evaluation did comes first, one level deeper |
| `queue_injection` | recorded at the call, with the tokens (not when the queue is parsed); in a decorator not repeated as `op:add_members` |
| `keep` | recorded (`op:keep`) |
| Entity and value tokens | `Name /*entity*/`, `42 /*value*/`, also in `pretty_string_of`; a constant reflection `std::meta::reflect_constant(42) /*entity*/` |
| Implicit instantiations | `template<> struct S<int>` too; members from GCC's declaration printer |
| Template patterns | printed when touched (decorator before the template-head), head `template<parameters>` without default arguments |
| Access | labels computed from the members (an injected `private:` shows as a label before the member) |
| Annotations | written ones kept in the tokens unless metaprogramming changed that entity's annotations; then the final list in front |
| Not shown | friends, static_asserts, consteval blocks, compiler-generated members |
| Compile-time | `pretty_string_of (token_sequence)` (no `token` overload) and `note_at (token_sequence)` |

### Tests

`token-injection/dump-injection-macros.C` (raw, receiver, expression,
operator macros, token sequence variable, nested expansion, entity and
value tokens), `token-injection/dump-injection-queue.C` (queue_injection
from a block and from a helper into a namespace, an expansion nested in
queued tokens, immediate_injection, at_runtime),
`token-injection/dump-pretty-string-of.C` (`pretty_string_of`, braced
lists, marks, `display_string_of` unchanged, `note_at (ts)`),
`decorators/dump-injection-decorator.C` (decorator runs, every builtin,
the operations, work-queue rounds, on_derived, on_finalize,
on_instantiation, a decorator macro), `decorators/dump-class-final.C`
(added and removed members, an added base, a replaced body and
initializer, annotations, a written macro call, an explicit
specialization, an implicit instantiation, a consteval block, an untouched
class not printed). `native_call` was checked by hand (it needs a
library).
KNOWN_ISSUES 370-377.


## Additions to a complete class

**Changed** (branch `own-decorator`): only the `on_finalize` /
`on_definition` metafunctions of the class's own decorators (and of its
members' decorators) may still add to a complete class; a consteval block
or another entity's decorator gets "'C' is complete; only its own
decorators can still add to it".

Branch `lazy-complete` (user decisions of 2026-12-02: "members can be
added to a completed class"; deferred completion dropped, see the end of
this section). Tests: `token-injection/complete-class-add-*.C` (members,
neg, friends, finalize, base-neg), `token-injection/add-base-spec-hooks.C`,
`decorators/set-body-redefinition.C`.

A class is complete at its closing brace, as in standard C++ (and as
before: its decorators and its work queue run at `}` on the open class,
then `finish_struct`). Layout edits (`add_base`, data members, virtual
functions, ...) are possible only while it is open: from its own
decorators, its work queue (`on_class_completing`, `on_derived`) and
consteval blocks in its body. `is_open (^^C)` is false after `}`.

### What may be added afterwards

`queue_injection (^^C, seq)` from a consteval block (wherever its queue is
drained: namespace scope, a class body, a function body, a consteval block
evaluated at instantiation), and `add_members` / `queue_injection (cls,
...)` results of metafunctions run on the complete class (`on_finalize`,
`on_definition`; `cp_metaclass_run_thens` kinds 2 and 9, and
`cp_decorator_apply_open` for a class that is complete rather than open),
go to `cp_inject_into_named_class`. It replaces mainline's blanket error
"class 'C' is already complete: 'add_members' after its work queue"
(which remains for a class that is only declared).

Which classes (`cp_complete_class_addable_p`): with `-ftoken-injection`, a
complete named class that is not a closure, an anonymous aggregate, a
template or a member of a dependent class, and not local; a class template
specialization (implicit or explicit) if it is not dependent. Anything
else: the old "'queue_injection' into the class 'C' is allowed only from a
decorator of that class".

How: the class is reopened like the lazily declared special members are
added (`push_to_top_level`, `push_nested_class`, `TYPE_BEING_DEFINED` for
the duration, a parser of its own over the materialized tokens with
`num_classes_being_defined = 1`, `cp_parser_member_specification_opt`).
`finish_member_declaration` adds functions with `add_method` (which
updates the sorted member vector of a complete class);
`cp_finish_complete_class_addition` moves the new declarations to the end
of `TYPE_FIELDS` and enters the non-functions (static data members, nested
types, aliases, enumerators) in the member vector. Function bodies are
parsed at once (in-class definitions are inline with the class's linkage);
the class lookup cache is invalidated. Lookups made before are not
revisited.

Allowed: non-virtual member functions and member function templates,
static member functions, static data members (also `inline`, `constexpr`,
templates), nested classes and enumerations, aliases and typedefs, friend
declarations (hidden friends, found by ADL from then on; friend classes).

Rejected by `cp_complete_class_addition_ok` (called from
`finish_member_declaration` while members are added to a complete class),
each with "cannot add a ... to the complete class 'C'" and the note "'C' is
complete since its definition" ("since it was instantiated" for an
implicit instantiation): non-static data members (also anonymous unions),
virtual functions, functions that override a virtual function of a base
(`look_for_overrides`; they would silently not be virtual), constructors
(also templates), destructors, copy and move assignment operators,
using-declarations, the first conversion function of the class
(`find_member_slot` cannot add the conversion slot to a complete class).
`add_base` on a complete class keeps its error and gets the same note.

### set_body and redefinitions

`cp_set_body` records where it gave each function its body
(`set_body_sites`, `cp_set_body_site`); `duplicate_decls` adds "body given
by 'set_body' here" after "previously defined here" when a later
definition redefines such a function (`decorators/set-body-redefinition.C`:
a member declared only and given a body by its decorator, then defined out
of class; a namespace-scope definition whose decorator replaced the body,
then defined again).

### Deferred class completion (dropped)

Branch `lazy-complete-full` (tag `lazy-complete-full-2026-12-02`) keeps an
implementation in which, with `-ftoken-injection`, a named non-template
class was not completed at `}` but at the first use that needed it
complete (`complete_type`, `lookup_member`, `push_nested_class`), or at the
end of the translation unit, so that it could still be modified from
outside until then. The user dropped it: it changes the meaning of valid
standard programs that use none of the extensions, because late-parsed
member function bodies, default arguments, NSDMIs and noexcept-specifiers
are parsed at the completion point and see the declarations made after
`}`; and layout changes after `}` are not wanted. Compiled on that
branch's build:

    int h (long) { return 0; }
    struct C { int f () { return h (0); } };
    int h (int) { return 1; }
    int main () { return C ().f (); }   // exit 0; with deferral 1

Other differences found: a later `using namespace N;` made a name in a
body ambiguous (valid program rejected); a later overload with a default
argument made a call ambiguous; a class template instantiated from a body
saw overloads declared after `}` (its point of instantiation moved); an
explicit specialization declared after `}` and before the first use was
accepted instead of "specialization after instantiation".

KNOWN_ISSUES 394-395.

## Modules round 2: metaprogramming entities across modules, injected module declarations, native libraries of modules

Branch `modules-2` on `6347b267d49`. Tests: `g++.dg/modules/tokseq-2` to
`tokseq-6`, `tokseq-inject-module-neg.C`, `native-lib-1`, `native-lib-2`,
`g++.dg/token-injection/native-require-neg.C`.

### 1. What works across a module boundary

Tested with a named module (`export module m;`, importer `import m;`)
and, for macros and decorators, a header unit (`import "x.h";`):

| Exported by the module, used in the importer | Result |
|---|---|
| raw-token macros `name!(...)`, receiver macros `x.name!()`, `macro_expr` (free function, friend), operator macros (also selected inside a template instantiated in the importer) | worked already (`tokseq-2`) |
| decorators returning `decorator_result` (`add_members`, `define_outside`, `on_finalize`, `on_class_completing`, `on_definition`, `on_derived`, `on_instantiation`) applied in the importer to classes, functions, class templates (before and after the template-head); decorator macros `@m{...}` | worked already (`tokseq-3`) |
| a class changed in the module: members added by `add_members` and a consteval block, a base added by `add_base` (layout, virtual function of the base), an annotation added by `annotate` | worked already |
| ... a data member removed by `remove` | **fixed**: "failed to read compiled module cluster: Bad file data" at the first use of the class |
| ... a member function, typedef, nested type removed (also from an `on_class_completing` hook) | **fixed** (same cause; ICE in `tree_value` for a removed typedef) |
| `on_derived` metafunctions attached in the module, run for classes (and class template specializations) derived in the importer | **fixed**: were lost (TU-private table) |
| class templates decorated in the module (decorators after the template-head, `on_instantiation`, decorated members), instantiated in the importer | **fixed**: the decorators did not run (TU-private tables) |
| function templates decorated after the template-head in the module, specializations used in the importer | **fixed** (same cause; `decorated_templates`); variable templates: not streamed (KNOWN_ISSUES) |
| `annotate` / `remove` of annotations in the importer on imported entities; metafunctions in consteval blocks of the importer; a class template with a member consteval block that injects per specialization, instantiated in the importer | worked already |
| header units: macros, decorators, decorator macros, a decorated / modified class, on_derived | work (`tokseq-5`) |

#### Fix 1: the decorator state of classes goes with the class definition

The decorator tables keyed by a class or class template
(`decorated_on_derived`, `decorated_on_instantiation`,
`decorated_class_specs`, `decorated_template_members`,
`decorated_class_templates`; parser.cc) are written with the class
definition: `trees_out::write_class_def` writes one more tree,
`cp_module_class_side_data (type)` (null for almost every class), and
`trees_in::read_class_def` gives it to `cp_module_set_class_side_data`,
which enters it in the importer's tables unless the class has entries
already. Being part of the class definition, the trees take part in the
dependency walk and are loaded lazily with the class; dependent decorator
expressions of a template are streamed in the context of the template.
Locations are not streamed: the entries get the location of the class
(the module's source, "In module m, imported at ..."). The registration of a
function template with decorators after its template-head
(`decorated_templates`) goes with the definition of the template the same
way (`write_function_def` / `read_function_def`,
`cp_module_fn_side_data`); variable templates are not done.

#### Fix 2: removed members

A removed member is unlinked from `TYPE_FIELDS` and the member vector,
but still referenced, at least by the body of the consteval block that
removed it (`^^C::m`). The module writer refers to a data member by name
lookup in its class (`tt_data_member`) and to other members by a merge
key in the class; the reader cannot find a removed one. Now:

- the bodies of consteval blocks outside templates are not written
  (`write_function_def`: a declaration without a body; the reader does not
  install a null body). They have been evaluated where they appear and
  are never needed again.
- a removed data member that is still reachable otherwise is written by
  value (`decl_node`), with merge kind `MK_unique` (`get_merge_kind`).
  Other removed members cannot be written by value (KNOWN_ISSUES).

### 2. Module and import declarations cannot come from injected tokens

Owner decision: tokens produced by metaprogramming come after
preprocessing and after dependency scanning, so they cannot change the
module structure of a translation unit.

Before: in the middle of a line, `import x;` / `module;` in injected
tokens were ordinary identifiers ("'import' does not name a type"); at
the start of a line inside a token sequence literal the preprocessor
treated them as module directives: `import "h.h";` tried to load the
header unit while preprocessing, `import <vector>;` was a fatal error,
`module;` gave "module-declaration only permitted as first declaration",
`module :private;` "sorry, unimplemented".

Now:

- The main lexer turns the recognition of module directives off between
  `^^{` and its closing brace (`cpp_set_module_directives`, a new libcpp
  entry point that clears and sets `NODE_MODULE` on the four module
  keyword nodes; called from `cp_lexer_get_preprocessor_token`, which
  already counted the braces of token sequence literals). The contents of
  a literal are plain tokens.
- `cp_materialize_injection`, which every injection goes through
  (`queue_injection`, `immediate_injection`, macros of every kind,
  decorator macros, `define_outside`, `add_members`, `at_runtime`, native
  results, per-instantiation parses), scans the tokens
  (`cp_reject_module_tokens`). At the start of a declaration or statement
  (the first token, or after `;`, `{`, `}`), optionally after `export`:
  `module` followed by `;`, `:` or an identifier, or `import` followed by
  an identifier, `<`, a string or `:` (the P1857 rule for the start of a
  line), and the preprocessor's module keywords anywhere, are
  "a module-declaration cannot come from injected tokens" /
  "an import-declaration cannot come from injected tokens; write the
  import in the source file" at the token, with the note "the tokens are
  injected here" at the injection. The declaration is dropped up to its
  `;`, which stays (an empty declaration), so parsing goes on without
  follow-on errors. Tokens inside a nested token sequence literal are
  data and are not looked at.
- `export` on an ordinary declaration in injected tokens is unchanged and
  works: the entity is exported (`tokseq-6`: define_outside, queue_injection,
  a raw-token macro, an export block); `import` and `module` used as
  ordinary identifiers in injected tokens are accepted.

### 3. Native macro libraries required by a module

    // m.cppm
    module;
    #include <meta>
    export module m;
    consteval { std::meta::require_native_library ("mymacros"); }
    export extern "C" std::meta::native_result my_fn (const char *);
    export consteval std::meta::token_sequence
    mac (std::meta::token_sequence, std::meta::token_sequence a)
    { return std::meta::native_call (^^my_fn, a); }

    g++ ... -fnative-macro-path=lib/ -c m.cppm       # loads lib/libmymacros.so
    g++ ... -c use.cpp                                # import m; finds gcm.cache/libmymacros.so
    g++ ... -fnative-macro-path=lib/ -c use.cpp       # or lib/libmymacros.so

- `consteval void std::meta::require_native_library (string_view name)`
  (`__builtin_token_seq (15, name)`): a library *name*; `lib<name>.so` on
  ELF (`lib<name>.dylib` on Darwin, `<name>.dll` on Windows). A path or an
  empty name is an error. Evaluated like `native_call`: once, never in a
  speculative evaluation. It loads the library at once, searching the
  directories of the new option `-fnative-macro-path=<dir>` (repeatable,
  implies `-fnative-call`), and records the name.
- The names recorded in a translation unit that writes a CMI (module
  interface, partition, header unit) are written to the CMI, section
  `.gnu.c++.nat` (`module_state::write_native_libs`), only when there are
  any.
- Reading a CMI, for every module loaded (direct and indirect imports,
  in `read_language`), `read_native_libs` loads each name
  (`cp_native_require_library`): searched in the `-fnative-macro-path=`
  directories in order, then in the directory of the CMI. Each name once
  per compilation (a set of names), each library is `dlopen`ed once and
  joins the list `native_call` searches (after the `-fnative-macro-lib=`
  libraries, which are still loaded at the first call). Loading a library
  for an imported module turns `-fnative-call` on, so the importer needs
  no flag at all.
- The loaded file is a dependency: `deps_add_dep`, as `depend_on_file`
  does, so `-MD` lists it (`native-lib-1_c.C` checks the .d file).
- Not found: at the module ("In module m, imported at use.cpp:2:1:"),
  "module 'm' requires the native macro library 'mymacros'
  ('libmymacros.so'), which was not found" with the note "searched:
  dir1, dir2, gcm.cache/"; in the interface itself "native macro library
  'x' ('libx.so') not found" and the directories, or "no directory was
  searched; use -fnative-macro-path=". A library that is found but
  cannot be loaded: the `dlopen` error, and "the library is required by
  module 'm'".

How a build system learns about the library: not from dependency
scanning (`-fdeps-format=p1689r5` sees neither the requirement, which is
made by constant evaluation, nor the file). The minimum is the `-MD`
output of the compile of the interface and of every importer, which lists
the library file that was loaded, so a relinked library triggers
recompilation, as for a header. The build system must build the library
before compiling the interface; that ordering has to be declared by hand
(CMake: `target_native_macros`, contrib/token-injection/cmake), or the
library can be built by the same rule that produces the CMI's directory.

Open questions for the project owner:

1. Search order and places: `-fnative-macro-path=` first, then the CMI's
   directory. Should the directory of the interface's source, or the
   output directory of the CMI for the interface itself, be searched too?
   Should a mapper (like the module mapper) answer "where is library X"?
2. Cross-compilation and different hosts: the library runs in the
   compiler, so it must be built for the host the compiler runs on; a CMI
   only carries a name. Nothing checks that the library found is the one
   the module was built with (no version, no hash in the CMI).
3. Dependency scanning: P1689 output has no field for it; should the
   compiler emit the requirement in some scanner-visible form (an
   attribute on the module-declaration would be visible to a scanner
   that parses it; a consteval call is not)?
4. Should an importer that never calls a native macro pay for loading
   (now: loaded at import, ~1 ms, and the error is reported even if no
   macro is used)? Lazy loading would postpone the error to the first
   call.
5. Should requirements of imported modules be re-exported into the CMI of
   an importing interface (now they are not needed: indirect imports are
   read anyway), and should `-fnative-macro-lib=` in the interface's
   compile also be recorded (now only names given to
   `require_native_library` are)?

### 4. The support library as a module

Two shapes work with this compiler (and with the release compiler
`install-rel6`, dc6917caf7d); the scripts are in
`/opt/p3294/scratch/modules-2/ti/` (`ti.cppm`, `ti_macros.h`, `adapt.sh`,
`bench.py`).

- **Header unit** (recommended): `g++ -fmodules -fmodule-header -c
  token_injection.hpp`, then `import "token_injection.hpp";` in place of
  the `#include`. Macros (`METALIB_EVAL`, `METALIB_INJECT`, ...) and
  `std::meta` come with it; nothing else changes. `compile_time`,
  `derive_bridge`, `token_entities` compile and pass.
- **Named module `ti`**:

      module;
      #include <algorithm>   // ... every standard header the library includes
      #include <meta>
      export module ti;
      export extern "C++" {
      #include "token_injection.hpp"   // its #includes are now no-ops
      }

  The library's declarations stay attached to the global module and are
  exported. A named module cannot export macros, so importers include
  `ti_macros.h` (generated with `-E -dM`, the `METALIB_*` / `TIN_*`
  macros), and they must `#include <meta>` themselves: user code and the
  macros name `std::meta`, which `ti` only reaches through its global
  module fragment, and the reflection builtins look up `std::vector` by
  name where they are evaluated ("couldn't look up 'std::vector'",
  upstream reflect.cc). `compile_time` and `token_entities` pass;
  `derive_bridge` hits an upstream checking assertion
  (`transfer_defining_module`, `imported_temploid_friends`) when it
  includes `<format>` / `<unordered_set>` *after* `import ti;` (a release
  build has no checking and compiles it); with the standard headers
  included before the import it passes.
- Left out: the derive decorator tests (`derive_decorators`,
  `derive_before_head`; the removed decorator forms, being ported
  separately), the run-time mode (`TOKEN_INJECTION_RUNTIME` is a macro;
  it needs a second module built with it) and the native tests (need the
  CMake build of the native library).
- No compiler bug of this fork was found on the way; the CMI of `ti`
  contains no token-injection state (the library has no decorated classes
  or consteval blocks at namespace scope).

Timing (`-c -O0 -o /dev/null`, user+sys, median of 5, max RSS; machine
load 25-55 on 24 CPUs from other agents' builds, about four times the
quiet-machine times of `bench/README.md`, so compare within a column):

| step | release compiler `install-rel6` (dc6917caf7d, `-O2`, release checking) | this branch, `build-int` (`-O0`, checking) |
|---|---:|---:|
| build the BMI once: header unit `token_injection.hpp` | 11.5 s, 309 MB (CMI 21.0 MB) | 69.3 s, 257 MB (21.1 MB) |
| build the BMI once: named module `ti` | 10.6 s, 342 MB (CMI 17.2 MB) | 70.0 s, 277 MB (17.2 MB) |
| TU with only the library: `#include` | 8.68 s, 304 MB | 42.2 s, 235 MB |
| ... `import "token_injection.hpp";` | 0.04 s, 26 MB | 0.10 s, 37 MB |
| ... `#include <meta>` + `import ti;` + `ti_macros.h` | 2.24 s, 172 MB | 9.25 s, 167 MB |
| ... `import ti;` alone (not usable: no `std::meta`) | 0.02 s, 25 MB | 0.08 s, 36 MB |
| `support/tests/compile_time.cpp`: `#include` | 9.57 s, 320 MB | 48.2 s, 262 MB |
| ... header unit | 3.49 s, 218 MB | 24.2 s, 193 MB |
| ... `<meta>` + named module | 3.67 s, 232 MB | 23.6 s, 217 MB |
| build the BMI once: header unit `<meta>` | 2.69 s, 110 MB | (not measured) |
| TU with only `#include <meta>` | 1.51 s, 100 MB | |
| TU with only `import <meta>;` | 0.02 s, 25 MB | |

Load average during the release-compiler runs 26-33, during the
`build-int` runs 27-58 (24 CPUs). Imports are lazy: a TU that imports and
uses nothing pays almost nothing; `compile_time.cpp` pays for what it
instantiates and evaluates (the generator and the cppsyn macro), which is
the remaining 3.5 s (release) of the 9.6 s. Relative to `#include`, the
header unit saves 64% (release) / 50% (checking) of `compile_time.cpp`
and 99% of a TU that only includes the library; the named module is about
as fast once `<meta>` is included, which then dominates its fixed cost
(`<meta>` alone: 1.5 s include vs 0.02 s import). `import std;`
itself was not measured (`bits/std.cc` does not export this fork's
`<meta>` additions); a header unit of `<meta>` is the equivalent and costs
2.7 s to build once.

### Decisions taken where the brief was silent

| Point | Choice |
|---|---|
| Spelling of the requirement | `std::meta::require_native_library ("name")`, a plain consteval function in `<meta>` (no attribute) |
| Name to file | `lib<name>.so` / `lib<name>.dylib` / `<name>.dll`; a name with a directory separator is an error |
| When the importer loads | when the CMI is read (every loaded module, also indirect imports), not at the first call |
| Search order | `-fnative-macro-path=` in order, then the CMI's directory; the interface itself searches only `-fnative-macro-path=` |
| `-fnative-call` in importers | turned on by loading a library for a module |
| Locations of streamed decorator entries | the location of the class |
| Recognition of module declarations in injected tokens | the P1857 line-start rule, applied at every declaration/statement start; the rejected declaration is dropped up to its `;` |
| Bodies of consteval blocks in CMIs | not written (outside templates) |
| `export` in tokens injected inside an export declaration | accepted (redundant), the implicit export kept |
| Support library module shape | header unit recommended; named module `ti` = standard headers in the global module fragment + `export extern "C++" { #include }`, macros in `ti_macros.h` |

### 5. After the merge with mainline 8be9db61fea: the new operations across modules

Tests `tokseq-7` (run), `tokseq-8` (diagnostics), `tokseq-9` (run).

| In the module interface | In the importer |
|---|---|
| `set_body` on a namespace-scope function (inline or not) and a member function defined in its class | the new body (it is what was parsed and streamed) |
| `set_initializer` on a `constexpr` variable, a non-static data member (from a consteval block), a static data member | the new initializer |
| `set_initializer` on parameters (default arguments) of an exported function | the new default arguments |
| a function template with a decorator after the template-head that calls `set_body` | works: the decorator runs per specialization in the importer (round 2) |
| `set_body` on a specialization the module does not instantiate | **lost** (KNOWN_ISSUES 444) |
| a namespace-scope function removed by its own decorator, replaced by `define_outside` (exported, or module-local and used by an exported function) | the replacement only; a removed function without replacement is not visible; only the replacement is emitted |
| ... when the name is also bound by an imported module (`BINDING_VECTOR`) | **fixed**: was "its binding cannot be undone"; now taken out of the current slot (KNOWN_ISSUES 374) |
| `function_body_of` / `initializer_tokens_of` of an imported entity | throws "not written in this translation unit" / "not recorded" (KNOWN_ISSUES 256, 444) |

`export` in tokens injected from inside an export declaration (the
`define_outside` of an exported decorated declaration): those tokens were
already parsed in the export declaration, so their declarations are
exported implicitly, and an `export` they spell was "'export' may only
occur once in an export declaration". Now a redundant `export` on an
injected token is accepted (decision: keep the implicit export, accept the
explicit one, so the same decorator works on exported and non-exported
declarations); `export export` written in source is still an error.

KNOWN_ISSUES 435-444.

## Who may change a declaration: the own-decorator rule, replace, discard

Branch `own-decorator` on `7842c6df94e` (user decisions of 2026-12-02,
milestones 续十八 to 续二十一; they replace the "found by lookup" tracking
of 续十五 and 续十七, which was dropped). Tests:
`decorators/own-decorator-neg.C`, `replace-chain.C`, `replace-neg.C`,
`replace-discard.C`, `discard-class.C`, `discard-class-neg.C`,
`complete-class-add-own.C`, the rewritten tests listed under "Tests" below.

### The rules

| Operation | Accepted from |
|---|---|
| `set_body (f, ...)`, `set_initializer (v, ...)` (also of a parameter: its function) | a decorator (or decorator macro) of `f` / `v` itself, while it runs: a variable before its initializer, a function before its body, a member at its own declaration, a class at `}`; directly or through any function it calls |
| `remove (a)`, `a` an annotation | a decorator of the annotated entity |
| `remove (r)`, `r` anything else | never: "'std::meta::remove' removes only annotations; to remove 'X' use 'return discard();' or 'replace' in a decorator of its declaration" (also from X's own decorator) |
| `add_members`, `queue_injection`, `add_base`, `annotate` on an open class | as before: its decorators, its members' decorators, its work queue (`on_class_completing`, `on_derived`), consteval blocks in its body. Class-level work only adds |
| additions to a complete class | only `on_finalize` / `on_definition` metafunctions of the class's own decorators or of its members' decorators; anything else: "'C' is complete; only its own decorators can still add to it" |
| `replace (tokens)`, `discard ()` | only as the result of a decorator of the declaration itself (not of a hook, not of a decorator that runs on a specialization) |

Implementation of the check: `cp_decorator_owner` (parser.cc, GC root) is
the entity a decorator runs on while it is evaluated, null everywhere
else. `cp_metaclass_apply_ops_1` sets it for mode 0 (a decorator) and
clears it for the hook modes; `cp_decorator_macro_apply` sets it to the
macro's target; `cp_parser_consteval_block` clears it. Nested evaluations
(helper functions, lambdas) see the same value, so "directly or through
functions it calls" needs nothing more. `cp_check_own_change` (reflect.cc)
compares `own_key (target)` with `own_key (cp_decorator_owner)`; `own_key`
maps a class or enumeration type to its TYPE_DECL, the pattern of a
template (class, function, variable) to its TEMPLATE_DECL, a parameter to
its function, an implicit typedef to its type's TYPE_DECL. Callers:
`cp_set_body`, `cp_set_initializer` (after the kind checks, so a reflection
of the wrong kind still gets the kind error), `cp_set_default_argument`
(owner: the function), `remove_annotation` (owner: the annotated entity).
A specialization obtained with `substitute` is not its template; a
reflection kept in a variable is not the decorated entity.

Rule 3: `cp_inject_into_named_class` takes `own`; only
`cp_metaclass_run_thens` (kinds 2 and 9, the results of `on_finalize` and
`on_definition` metafunctions of a class's own decorators) passes true.
`queue_injection (parent_of (m), ...)` from the `on_finalize` of a
member's decorator is turned into kind 9 for that class by
`cp_injections_to_ops` and injected into `DECL_CONTEXT (m)`.

### replace

`decorator_action::replace` (10). Detected in `cp_decorators_run` after a
decorator returned: with `add_members`, `discard` or a second `replace` in
the same result it is an error. Then:

1. `cp_replace_discard` (reflect.cc) discards the declaration: only at its
   first declaration (`DECL_UID` below the mark taken when the decorated
   declaration began: "cannot replace 'X': it was declared before this
   declaration"); `unbind_entity` takes the name out of its scope
   (namespace: `cp_unbind_namespace_function`, now also for a class name
   that shares its slot with a function or variable, `STAT_TYPE`; class
   being defined: `remove_class_member`, which also recomputes the special
   member flags; complete class: `unbind_complete_member`, the member
   vector only). A class (or class template) takes its members along
   (`discard_members`: recorded as removed, so member function bodies,
   default arguments and NSDMIs are not late-parsed, work queued by
   member decorators is dropped in `cp_fin_drain`, static data members are
   neither initialized nor emitted) and the friend functions first
   declared in it (`discard_friends`: hidden in their namespace, unbound
   with `cp_unbind_namespace_function`, not emitted). A variable or
   function is forgotten (`cp_forget_removed_decl`). A static data member
   with an in-class initializer: the initializer is skipped, not parsed,
   and the declaration is not finished (`cp_parser_static_member_initializer`).
2. What the new entity inherits (`replace_hooks`, `cp_ops_to_list`): the
   operations queued by the decorators that ran before (nearer to the
   declaration) and the rest of the replacing result: `define_outside`,
   `on_finalize`, `on_instantiation`, `on_class_completing`,
   `on_definition`, `on_derived`. A member's `on_class_completing` is not
   inherited: it joined the queue of the enclosing class, which stays, and
   runs once. The decorators that had not run (`replace_rest`) go to the
   new declaration. `thens` of the old entity is cleared.
3. At the end of the decorated declaration (`cp_parser_decorated_declaration_1`
   calls `cp_parse_replacement`): the tokens are materialized at the
   decorator's location and parsed in the same scope (namespace,
   member-specification, block). The first declaration goes through the
   decorated path (`replace_parse`) even without decorators, with
   `replace_inherited` applied before its own decorators run (they are
   applied with `cp_decorator_apply_open` at the start of
   `cp_decorators_run`); decorators written in the replacement come first
   (in written order), then those that had not run (written after the
   replacing one). It must declare an
   entity of the same name and kind (`cp_replace_kind`: class or class
   template, function or function template, variable or variable template,
   non-static data member, alias): "the tokens of 'replace' must begin with
   a declaration of 'X' of the same kind". The rest of the tokens are
   ordinary declarations of that scope.
4. A class replaced at `}`: `cp_decorated_class_closing` returns before its
   work queue (the hooks went to the new class).
5. Recursion (a replacement that is replaced again, directly or by the
   decorators it carries): `replace_depth`, limit `DECORATOR_QUEUE_ROUNDS`
   (256): "'replace' replaced 'X' more than 256 times in a row".

Order of decorators: they apply in the order written ("Decorators run in
the order written" below), so in `@a @b @c D` with b replacing D by D', a
has run (its hooks go to D') and c has not (it runs on D', after the
decorators written on D'): the same as `@d1 @d2 @c D'` with a's hooks,
where `@d1 @d2` are written in the replacement tokens.

Dump (`-fdump-lang-injection`): `op:replace` at the result, `replace` when
the tokens are parsed, `discard` records for the work queue of a replaced
class and for work queued for discarded members.

### discard

`decorator_action::discard` (11). In `cp_decorators_run` it becomes a
`thens` entry (kind 11, the decorator's location, and the `define_outside`
operations of the same result, taken out of the ordinary ones). The
entity is processed completely: the remaining decorators, the work queue,
completion, `on_definition`, `on_finalize` of it and of its members, all
`define_outside` of the other decorators, and what they inject. In
`cp_metaclass_run_thens` the entry is moved to `pending_discards`; at the
end of each round of `cp_fin_drain` `cp_run_pending_discards` does the
last step for each:

1. `cp_discard_unbind`: the name is unbound (`unbind_entity`; friend
   functions first declared in a class go with it, unbound from their
   namespace); a variable is not emitted and its initializer does not run
   (`cp_forget_removed_decl`, which drops the dynamic initialization).
2. The `define_outside` chained to the discard are parsed: they may
   declare the name again (`define_outside(^^{ using S = Impl; })
   .with_next(discard())`).
3. `cp_discard_finish` records the entity as removed: later splices of a
   reflection of it, entity tokens and odr-uses give "'X' was removed"
   with a note; ordinary name lookup finds nothing (`lookup_member`
   ignores removed members of a class without a member vector), and the
   lookup errors get the "was removed here" note
   (`cp_parser_diagnose_invalid_type_name` now calls
   `cp_note_removed_name` too).

`cp_fin_drain` loops until neither the fin queue nor `pending_discards`
has entries, since step 2 may queue more work.

Bodies are parsed as usual (a discarded function's body, the member
function bodies of a discarded class). A discarded member of a complete
class stays in `TYPE_FIELDS` (the layout is done): `members_of` still
lists it; only its name is unbound. The same name may be declared again,
with no restriction (user decision); conflicts with uses of the old entity
are the author's responsibility.

A class template decorated before its head, a function template, a
variable template: as for the other entities. Per specialization (a
decorator after the template-head, a member decorator of a class
template): an error, like replace.

### decorator_action

`decorator_result::kind` is `std::meta::decorator_action` (`<meta>`), a
scoped enumeration with `int` as underlying type, keeping the old values
(keep 0, add_members 2, define_outside 3, on_finalize 4,
on_instantiation 5, on_class_completing 6, on_definition 7, on_derived 8)
plus replace 10 and discard 11; 1 is unused, 9 is the compiler-internal
kind of a metafunction's `queue_injection`. The compiler reads the field
as an integer (`cp_decorator_result_ops`), so nothing else changed;
`cp_dump_op` knows the two new kinds. Factories `replace (token_sequence)`
and `discard ()`.

### Decisions taken where the brief was silent

| Point | Choice |
|---|---|
| Replace at a redeclaration | only at the first declaration (an earlier declaration could have been used) |
| What replace transfers | queued define_outside and on_* operations of the decorators that ran, and of the replacing result; not a member's on_class_completing (already in the enclosing class's queue); not the hooks of decorator macros (KNOWN_ISSUES) |
| replace combined in one result | with add_members, discard or another replace: an error (they would act on the discarded entity); with define_outside and on_* operations: they go to the new entity |
| When discard unbinds | after all queued work of the entity and what it injected; the define_outside chained to discard (the same result) after the unbinding, the other decorators' define_outside before, so that both "declare the name again" and "other work names the entity" work |
| discard twice (`@dis @dis`) | the same as once |
| A replace by a later decorator after an earlier discard | the discard is dropped (it asked to discard the old entity), its define_outside go to the new entity as ordinary ones |
| `members_of` after discard of a member of a complete class | still lists it (only the name is unbound) |
| Member decorators of class templates | run per specialization: replace and discard are errors there |
| set_body / set_initializer of the wrong kind of entity from a consteval block | the kind error comes first, then the owner check |
| Additions after completion by a member's decorator | allowed (on_finalize of a member's decorator adds to its class): the member is part of the class's own declaration, and member decorators already add to the open class |
| `remove (r)` of a declaration by its own decorator | an error that points to discard / replace (the immediate form would have meant "the body is not parsed, the initializer does not run"; replace covers that) |
| A static data member with an in-class initializer that is replaced | its initializer is not parsed |

### Tests

Rewritten (they relied on class-level `remove`, `set_body`,
`set_initializer` or on additions to a complete class from a consteval
block): decorators `basic-replace.C`, `chain-replace.C`,
`decorator-result-replace.C`, `decorator-result-templates-replace.C`,
`exit-alias-replace.C`, `exit-value-replace.C`, `exit-variable-replace.C`,
`exit-void-order-replace.C`, `neg-templates-replace.C`,
`nested-copy-replace.C`, `replace-function.C` (renamed from the `*-remove`
versions), `exit-chain.C`, `exit-interface.C` (`@interface` builds the
pure virtual members and returns `replace`), `has-definition-together.C`,
`remove-annotation-value.C`, `remove-annotation-neg.C`,
`annotate-inject-neg.C`, `dump-class-final.C`,
`dump-injection-decorator.C`, `scopes-set-body.C`, `set-body-errors.C`,
`set-body-replace.C`, `set-default-argument.C`, `set-initializer.C`,
`set-initializer-neg2.C`; token-injection `remove-members.C` (replace of
each kind of member), `remove-hook.C`, `remove-template.C`,
`remove-visibility.C` (replace visible at once, discard after completion),
`remove-use-neg.C` (uses after discard), `remove-neg.C`,
`remove-annotation.C`, `complete-class-add-members.C`,
`complete-class-add-friends.C`, `complete-class-add-neg.C`,
`inject-queue-ns-neg.C`. Deleted: `exit-template-remove.C`,
`remove-function-neg.C` (their cases are in `replace-neg.C`,
`own-decorator-neg.C`). Module tests from the merge of mainline
`2a98aefe0d8` (they used class-level `remove`, `remove` of functions and a
consteval block's `set_initializer`): `modules/tokseq-3` (a member
discarded by its decorator; the importer only adds annotations),
`tokseq-4` (members discarded by their decorators), `tokseq-5` (likewise
in a header unit), `tokseq-7` (replace and discard of exported and local
functions, a data member's own `set_initializer`), `tokseq-8`, `tokseq-9`
(replace with a name also bound by an imported module).

KNOWN_ISSUES 445-452.

## Module reflection and add_module_export

Branch `module-reflect` on `2a98aefe0d8`. User design: `recon/milestones-r1.md`
section 续二十四. Tests in `g++.dg/modules`: `modrefl-1` (the four kinds of
translation unit, queries, module-attached entities), `modrefl-2`
(partitions, export import, entities of another module), `modrefl-3`
(decorators, class and function bodies), `modrefl-4` (the library wrapper,
header `modrefl-4.h`), `modrefl-5` (what is not exported stays invisible),
`modrefl-neg-1.C` and `modrefl-neg-2.C` (the exceptions).

### Specification

All in `<meta>`, namespace `std::meta`. The queries need `-freflection`;
`reflect_module` is in the token-injection part (`-ftoken-injection`, the
macro form also `-fproc-macro`).

    consteval bool is_module(info r);
    consteval bool is_module_partition(info r);
    consteval string_view module_name_of(info r);
    consteval info current_module();
    consteval bool is_module_interface_unit();
    consteval bool is_module_implementation_unit();
    consteval bool is_module_partition_unit();
    consteval void add_module_export(info what, info ns = {});
    consteval info reflect_module(string_view name);
    consteval token_sequence reflect_module(token_sequence, token_sequence name);  // the macro

**A reflection of a module** is a new kind of reflection. It represents a
module or a module partition (`a.b`, `a.b:part`); two reflections of the
same module compare equal, whatever way they were obtained and in
whichever translation unit (they can cross a CMI in a constexpr variable).
`is_module` is true for it, `is_module_partition` for a partition;
`module_name_of` and `display_string_of` give the name as written in an
import-declaration. Every other predicate is false for it; every other
query throws `std::meta::exception` (`identifier_of` too: a module name is
not an identifier; `has_identifier` is false). `module_name_of` of
anything else throws. A module reflection can be a template argument.

**`reflect_module!(a.b)`, `reflect_module!(a.b:part)`,
`reflect_module!(:part)`** (raw-token macro, the name written without
quotes; `std::meta::reflect_module!(...)` qualified works too): the
reflection of that module. `:part` names a partition of the module of the
translation unit. The translation unit must import the module directly
(an import-declaration of its own, not one reached through an `export
import` of another module), or be a unit of that module (the module
itself, or the partition of a partition unit), or import that partition.
Otherwise `std::meta::exception` naming the module ("reflect_module:
module 'x.y' is not imported by this translation unit ..."). Allowed in
any translation unit. The expansion is a call of
`std::meta::reflect_module("a.b:part")`, so the exception is thrown where
the expansion is evaluated and can be caught. `reflect_module (string_view)`
is the same with a string (public, an extra).

**`current_module()`**: the reflection of the module of the translation
unit: the module in a primary interface unit or an implementation unit,
the partition (`a:p`) in a partition unit, interface or implementation.
The null reflection in a translation unit that is not a module unit, in a
header unit, and in the global module fragment of a module unit (the
module-declaration has not been seen there).

**`is_module_interface_unit()`** (primary interface or interface
partition), **`is_module_implementation_unit()`** (implementation unit or
implementation partition), **`is_module_partition_unit()`** (interface or
implementation partition): about the translation unit, in the purview of a
named module unit; all false elsewhere, the global module fragment
included.

**`add_module_export(what, ns = {})`** exports from the module of the
translation unit, which must be a module interface unit (primary or
interface partition) in its purview. It can be called wherever a consteval
block may make changes: a consteval block at namespace scope, in a class
body or in a function body (the effect is at namespace scope), a
decorator, a macro, a work-queue hook. It is additive and idempotent.

| `what` | effect |
|---|---|
| an entity attached to this module, declared in this unit (function, variable, class, enumeration, class/function/variable/alias template, alias, concept) | exported as if its first declaration had been exported; `ns` must be omitted, null or its own namespace; already exported: nothing. Members follow the class; specializations follow the template; the enumerators of an unscoped enumeration follow it |
| an entity of the global module (global module fragment, included header) or exported by an imported module | as `export using ::q::name;` written in namespace `ns` (default: the entity's own namespace), which is made a purview namespace and exported; only the reflected declaration is exported, not the other functions of its name |
| a namespace (of this module or of the global module) | as `export namespace N { }`: the name only, not the members (recurse with `members_of` to export them); `ns` omitted or its enclosing namespace |
| a namespace alias | as `export namespace A = B;` in `ns` (default: where it is declared) |
| an enumerator of an enumeration of the global module or of another module | as `export using`; of an enumeration attached to this module: throws (export the enumeration) |
| a deduction guide | nothing (it is reachable with its class template) |
| a reflection of a module | as `export import m;`; `ns` omitted, null or the global namespace; the module must be imported directly (`reflect_module!` guarantees it for a reflection made here); a partition of this module is allowed (this replaces `export import :p;` and satisfies "interface partition is not exported"); a partition of another module, or this translation unit's own module, throws |

Throws `std::meta::exception` ("add_module_export: ..."): not a module
interface unit; called in the global module fragment ("outside the module
purview"); the null reflection; a value, object, parameter, base,
annotation, token sequence; a type that is not a class, enumeration or
alias; a specialization of a template; internal linkage (also in an
unnamed namespace), no linkage; a class member; a local entity; an `ns`
that is not a namespace or does not fit the rules above; the global
namespace; an entity with module linkage declared in another unit of this
module (export it there). Called outside a consteval block, decorator or
macro (a constexpr variable initializer): a hard error, as for `remove`.

The decorator idiom (`modrefl-3`):

    consteval decorator_result export_entity(info x) {
      if (is_module_interface_unit())
        add_module_export(x);
      return keep();
    }
    @export_entity int f();  @export_entity struct S { };  @export_entity namespace N { }

Without the `if`, the decorator throws outside a module interface unit.

The motivating use (`modrefl-4`):

    module;
    #include "lib.h"
    export module lib;
    consteval void export_all(info ns) {
      for (info m : members_of(ns, access_context::unchecked())) {
        add_module_export(m);
        if (is_namespace(m) && !is_namespace_alias(m))
          export_all(m);
      }
    }
    consteval { export_all(^^::lib); }

Extensions to the standard: `export` that is not on the first declaration
of an entity (an entity attached to the module is exported after it was
declared without `export`, possibly after uses); `export import` after
other declarations of the purview; an exported using-declaration of a
single function of an overload set (no source spelling exists); decorators
on namespaces (were "not implemented yet").

### Implementation

- **Representation**: `REFLECT_MODULE` (cp-tree.h), the handle is the
  identifier of the module's flat name (`module_state::get_flatname`).
  Equality is pointer equality of the identifiers (`compare_reflections`);
  streaming needs nothing new (the kind is written after the operand since
  round 1); not dependent, not substituted (pt.cc); TU-local for
  visibility (decl2.cc); printed `<module a.b>` (error.cc); mangled
  `mo <source-name>+ [P <source-name>+] E` (mangle.cc,
  `reflection_mangle_prefix`).
- **Metafunctions** (metafns.gperf, regenerated metafns.h): `is_module`,
  `is_module_partition`, `module_name_of`, `current_module`, the three
  unit queries (new kind `METAFN_KIND_BOOL_VOID`), `__reflect_module`
  (takes the reflection of a token sequence), `add_module_export` (new
  return kind `METAFN_KIND_RET_VOID`, `METAFN_KIND_VOID_INFO_INFO`).
  `process_metafunction` gives a module reflection to every other
  metafunction as a handle that is nothing (as for function-body
  reflections), so predicates are false and queries throw.
- **module.cc** (end of file): `module_reflect_current`,
  `module_reflect_unit_kind`, `module_reflect_name_of_tokens` (the tokens
  of a module name: identifiers, `.`, one `:`), `module_reflect_find` (the
  primary of the translation unit, its own partition, or a module in
  `modules` that `is_direct ()`), `module_reflect_export_import` (sets
  `exported_p` and `set_import (m, true)`, which is what `export import`
  does; `write_imports` then writes it as exported and the partition
  check in `write_begin` sees it in `exports`).
- **reflect.cc** `eval_add_module_export`: classifies `what`. An entity
  attached to this module (`DECL_MODULE_ATTACH_P`, not
  `DECL_MODULE_IMPORT_P`): sets `DECL_MODULE_EXPORT_P` on the decl and, for
  a template, its result (the writer asserts they agree). Everything else
  goes to name-lookup.cc.
- **name-lookup.cc** `module_export_using_decl (ns, decl)`: exposes and
  exports `ns` and its enclosing namespaces (`module_export_namespace`:
  `expose_existing_namespace`, purview, export), enters `ns`
  (`push_nested_namespace`, so it works from a class or function body),
  turns `MK_EXPORTING` on, and runs `do_nonmember_using_decl` with a
  lookup result that is just `decl` on the current slot of `ns`, as
  `finish_nonmember_using_decl` does (minus the check against imported
  bindings). For a function this adds an exported using entry to the
  overload set; for a variable, class, alias, template or namespace alias
  already bound in that slot it marks the declaration purview and
  exported (`set_instantiating_module`), which is what `export using` in
  the same namespace does. A namespace alias put into another namespace is
  declared anew (`do_namespace_alias` under `MK_EXPORTING`).
- **`<meta>`**: the declarations; `reflect_module` (string) is
  `__reflect_module (tokenize (name))`; the macro returns
  `^^{ ::std::meta::reflect_module(\(display_string_of(name))) }` (an
  interpolator inside a nested `^^{ }` does not reach the inner literal,
  so the tokens travel as a string).
- **parser.cc** (decorators on namespaces): `cp_parser_decorated_declaration_1`
  scans `[inline] namespace [attrs] a::inline b [attrs] {` or `= ` before
  parsing; when no other entity took the decorators, the namespace (new or
  reopened) or the alias is looked up by that name in the current
  namespace and the decorators run on it after its definition.

### Decisions taken where the brief said "decide" or was silent

| Point | Choice |
|---|---|
| `module_name_of` | added: `string_view`, the flat name ("a.b:part"), same as `display_string_of`; throws for a non-module |
| `current_module()` in the global module fragment | null (and the unit queries false): the module-declaration has not been seen; in a header unit null too |
| `current_module()` in a partition unit | the partition (`a:p`), not the primary module |
| String form | `reflect_module (string_view)` is public |
| Where the reflect_module exception is thrown | where the expansion is evaluated (catchable), `from()` is `^^__reflect_module` |
| Import requirement | direct import only (`is_direct`): a module reached through another module's `export import` is refused; the primary module and the partition of the unit are always allowed; header units refused |
| One function of an overload set | only that function is exported (not the overload set) |
| Namespace of the global module | the name only; recursion is the caller's (helper in `modrefl-4_a.C`) |
| Namespace alias | `export namespace A = B;` in `ns`; in its own namespace the alias itself is marked exported |
| Enumerators | of a global-module or imported enumeration: `export using`; of an enumeration attached to this module: throw ("export the enumeration") |
| Deduction guides | no-op |
| Using-directives | cannot be reflected; nothing to do |
| Specializations (`^^Box<int>`, `^^f<int>`) | throw ("export the template") |
| Module-linkage entity of another unit of this module | throw ("export it there") |
| Header unit (`-fmodule-header`) as the current unit | not a module interface unit: throws |
| Calls outside a consteval block / decorator / macro | hard error, as `remove` |
| Decorators on namespaces | implemented (they were an error): run after the namespace definition |

After the merge of the own-decorator rule (`7df893906eb`): a decorator
written on a namespace is that namespace's own decorator
(`cp_decorators_run` makes the namespace the decorated entity);
`add_module_export` is an additive operation and is allowed from any
context, own decorator or not. `replace` of a namespace is refused by its
kind check (a namespace is not a kind `replace` knows). Decorators run
in the order written ("Decorators run in the order written", below),
namespaces included; no `modrefl` test depends on the order (each
decorated declaration has one decorator).

KNOWN_ISSUES 480-489.
## Macros in templates (round 3)

User decisions of 2026-12-02 (`recon/milestones-r1.md` 续二十五 with its
correction, 续二十六, 续二十七). Branch `macro-templates` on mainline
`7df893906eb`. This section is written as the specification for other
implementations (the Clang port): the rules first, without reference to
GCC, then how GCC implements them, then the accepted deviations from
hand-written two-phase lookup.

### 1. The rules

The single goal (user): code that uses no macro keeps its meaning exactly.
Everything below only concerns code that contains a macro call. "Macro
call" means every expansion written with `!`: a raw-token macro
`name!(...)`, a receiver call `expr.name!(...)` / `expr->name!(...)`, an
expression macro call, a token sequence variable `name!`, the new call
forms of rule R4, and an operator expression that selects an operator
macro.

**R1. Every macro call in a template waits for the instantiation**,
whether or not the macro, its receiver or its arguments depend on a
template parameter.

- *In a block* of a templated function (a function template, a member
  function of a class template, a lambda or local class inside one of
  them, a generic lambda), the call starts a *deferred region*: the
  block-level statement that contains the call and everything after it up
  to the `}` of the innermost enclosing block. The region is kept as
  tokens and parsed, as template code, for each instantiation (with the
  template arguments known for every macro call in it); the result is
  then instantiated like hand-written code. Code before the region is
  parsed and checked at the definition as usual. A template that is never
  instantiated gets no diagnostic from a region.
- *Outside of a block* (a default argument, a default member initializer,
  the initializer of a variable template or of a static data member of a
  class template, a mem-initializer, a trailing return type, a
  noexcept-specifier, a template argument, ...), a call in an expression
  waits as one expression: its expansion is parsed at the instantiation
  as one expression.
- Not covered (unchanged): macro calls that produce declarations at
  namespace scope or at class scope (the start of a member-declaration of
  a class template, a decl-specifier-seq after a template-head, a
  parameter type); they are expanded where they are written, also inside
  a class template. In a decl-specifier-seq or type-specifier-seq outside
  of a block no expression can wait; a call there is expanded where it is
  written. The body of an expansion statement (`template for`) in a
  function that is not a template is not a template in this sense: a call
  there that does not depend on the loop variable is expanded at once.
- A region is delimited by the brackets of the source as written (rule
  R5): the `}` that closes it is found without expanding anything.
- In a region, declarations made before the call in the same block,
  function parameters, template parameters, and declarations made by the
  region itself are visible as in hand-written code. Implicit captures of
  a lambda whose body has a region are made from the tokens of the region
  (every name of a variable of an enclosing function, and `this` for a
  member).

**R2. Name lookup in a deferred region is that of hand-written template
code at the start of the region.** Unqualified names and names qualified
by a namespace are looked up as of the point where the region starts:
declarations that a namespace receives after that point are not seen,
both for the tokens written in the template and for the tokens a macro
produces. Argument-dependent lookup is done at the instantiation, for
every call (it cannot be told whether the call was dependent; accepted).
Details, each with its reason:

- An entity declared before the point and redeclared after it is seen
  (it is the same entity); default arguments added by the later
  redeclaration are seen too (tolerated).
- A function added to a namespace by a using-declaration after the point
  is not seen through that using-declaration; a using-directive after
  the point does not apply. Block-scope using-directives and
  using-declarations before the call apply (block scope is rebuilt).
- A hidden name (a friend declared only in a class, an undeclared
  library builtin) that a namespace-scope declaration after the point
  makes visible is not seen. Argument-dependent lookup still finds
  friends, including those of class template specializations made at the
  instantiation.
- Compiler builtins are declared before everything and are seen.
- An entity of an imported module or header unit is seen if the import
  is before the point (decided by the position of the import, not by when
  the compiler happens to load the entity).
- Explicit and partial specializations declared after the point are used
  at the instantiation (lookup does not see specializations; for
  hand-written code this situation is ill-formed, no diagnostic required).
- Class scope is not limited (members of the class are visible in member
  function bodies anyway; dependent bases are not looked into, see the
  deviations).
- A raw-token macro at namespace scope declared after the point is not
  found; the call is diagnosed as "macro 'm' was not declared at the
  point of definition of the template".
- Outside of a block (one waiting expression) the point is the call.

**R3. Macro arguments are never evaluated before the macro runs.** A
macro receives tokens; an expression macro's arguments are parsed to
select a declaration and that parse is reused where the expansion pastes
an argument whole (the parse cache), but nothing is evaluated unless the
expansion uses it.

**R4. New call forms.**

- `[: M :]!(...)`, `expr.[: M :]!(...)`, `expr->[: M :]!(...)`: `M` is a
  reflection of a macro: of a raw-token macro, or of an expression macro,
  whose reflection is that of its implementation function (R6). The
  macro is called on the tokens as a raw-token macro (no selection by
  parameter types), with the tokens of `expr` as receiver. A splice that
  does not depend on a template parameter is resolved at once and the
  call behaves like a call of the macro by name; one that depends waits
  (R1). A macro reflection works as a template argument
  (`template <std::meta::info M> ... [:M:]!(x)`; `f<^^twice>(4)`).
  Recognition: a balanced splice-specifier `[: ... :]` immediately
  followed by `!` and then `(`, `[` or `{`. So `[:r:] != x` (the token
  `!=`), `![:r:]` and `a.[:m:] != b` keep their meaning. A splice
  followed by `!` and no bracket is not a call.
- `C::m!(...)` for a class `C`, in particular `P::m!(...)` with a
  template parameter `P` (or another dependent class): the macros that `C`
  or a base of `C` declares as friends under the name `m`, as for
  `obj.C::m!(...)`, without a receiver. A raw-token macro among them gets
  an empty receiver; expression macros among them are selected with the
  arguments only (no argument-dependent lookup). A `C` that depends on a
  template parameter waits (R1). (Before this round `C::m!()` without a
  receiver found nothing.)

**R5. Brackets.** Within any bracketed scope (parentheses, brackets,
braces), expanding or not expanding the macros inside must not change
the position of the bracket that closes it. A single expansion need not
be balanced: a macro that produces only `{` and one that produces only
`}`, used as a pair in the same scope, are fine. A violation is
ill-formed, no diagnostic required. (The implementation does diagnose
the cases it sees: an expansion that closes the body of the function,
class or namespace in which the macro is called; in a deferred region,
an expansion that closes the block in which the region is, and a region
whose `}` cannot be found in the source.)

**R6. Declaration of expression macros.**

    template-head(opt) friend(opt) consteval name ! ( parameter-list ) = impl ;
    template-head(opt) friend(opt) consteval operator-function-id ( parameter-list ) = impl ;

(The second line, operator macros, since 2026-12-04; see the section
"Operator macro declarations; the annotation removed 2026-12-04".)

- The parameter list is used for overload resolution only. There is no
  return type. `impl` names the implementation function, a consteval
  function `(std::meta::token_sequence receiver, std::meta::token_sequence
  args)` that receives the tokens.
- A first parameter written with `this` (explicit object parameter
  syntax) makes a receiver macro, called as `obj.name!(...)` with `obj` as
  the first argument for overload resolution; otherwise the macro is
  called as `name!(a, b)`. A declaration is not considered for the other
  call form.
- At namespace scope and at class scope. At class scope the declaration
  declares a friend whether or not `friend` is written (macros are not
  members); it is found through objects of the class (`obj.name!()`), as
  `C::name!()` (R4) and by argument-dependent lookup. In a block it is an
  error.
- `^^name` is the reflection of `impl`. A name with more than one such
  declaration is ambiguous like an overloaded function name: an error.
- (Removed 2026-12-04: the annotation form
  `[[=std::meta::macro_expr(^^impl)]] decltype(auto) name(params) = default;`
  and its "both call forms".)

### 2. Implementation

This supersedes "Names in the region are looked up at instantiation (not
two-phase)" of the round 2026-12-02 b and "A non-dependent macro is
expanded at the definition" wherever it was said.

**R1 in blocks** (`parser.cc`). `cp_parser_statement_or_defer` already
probed every block-level statement of a function template
(`cp_defer_parser`) and deferred the rest of the block when a dependent
call was met (`cp_splice_defer_hit`, the region `late_macro_entry` with
`block_p`, `MACRO_EXPR_CALL`, parse at the instantiation by
`cp_late_parse_cache` mode 1 between `cp_region_begin` and
`cp_region_end`, `cp_region_tsubst`). Now `cp_macro_waits_in_block_p`
(the statement is probed and `cp_templated_context_p`: a template
parameter level that is not empty is in scope, which excludes the empty
level that an expansion statement outside of a template pushes) is asked
first by every place where a call is expanded:

- `cp_parser_macro_call` (all name forms, receiver forms, the splice
  form): `cp_parser_skip_waiting_macro_call` consumes the call (up to the
  `!` found by the recognizer, and the balanced argument brackets)
  without looking anything up, calls `cp_splice_defer_hit` and returns
  null, which the callers turn into an erroneous placeholder;
- token sequence variables in `cp_parser_splice_macro`;
- operator macros in `cp_parser_operator_macro` (the operator was
  selected; instead of the expansion the statement is deferred).

The statement is then parsed to its end with diagnostics buffered and
`errorcount` raised (code that receives an `error_mark_node` asserts that
an error was reported), and taken back as before. The mark for R2 is
taken at the first hit.

Implicit captures: `cp_region_note_captures` runs over the tokens of a
region in a lambda body with a capture-default: each identifier not after
`.`, `->`, `::` and not before `::` that names a variable or parameter of
an enclosing function is passed to `process_outer_var_ref`; `this` or a
name of a data member captures `this` (`lambda_expr_this_capture`, -1).

A token sequence variable whose value depends on a template parameter is
evaluated in a region with `cp_region_known_expr` (was "not implemented",
KNOWN_ISSUES 186).

**R1 outside of blocks.** `cp_parser_macro_call` computes `wait_expr_p`
(a caller that can take a waiting expression passed `dependent`, no
region is being parsed, no statement is probed, `cp_templated_context_p`).
A raw-token macro then waits with its arguments as tokens (the entry of a
type-dependent receiver: `raw_args_p`, now also with `qualified_p`,
`qual_class` and template arguments); an expression macro is selected as
before and its call waits as the existing dependent call (parsed
arguments, `arg_toks`) even when the selection succeeded, so mangling and
the parse cache are those of dependent calls. Callers in a
decl-specifier-seq or type-specifier-seq pass kind `-3` to
`cp_parser_splice_macro` and `cp_parser_receiver_macro_in_place`: no
waiting expression there.

**R2** (`name-lookup.cc`, `cp-tree.h`, `module.cc`). The mark is a value
of the decl uid counter (`allocate_decl_uid`) and the number of modules
read so far (`module_count`, new); `cp_lookup_mark_now`. Entries of
`late_macro_table` record it (`vis_uid`, `vis_modules`): the region (at
the first hit), a waiting expression, an expression macro call, an
operator mark. `cp_macro_expr_instantiate` and the operator re-parse
(`cp_operator_mark_end`) set it for their duration
(`cp_lookup_mark_scope`), together with the instantiation level
(`current_instantiation ()`); `cp_lookup_mark_active_p` is true only at
that level, so instantiations that the parse of a region causes are not
limited. An entry made while a mark is active takes that mark (a waiting
call inside a region parse).

The filter (`cp_lookup_mark_filter`, `cp_visible_at_mark_p`) is applied
to the value and type bindings found in `name_lookup::search_namespace_only`
(current-TU and imported slots), which serves unqualified and
namespace-qualified lookup; ADL uses its own walk and is not filtered. A
binding entry is visible if

- it is an `OVERLOAD` node of a using-declaration of a function, stamped
  when the using-declaration added it (`do_nonmember_using_decl`,
  `cp_stamp` in the GC map `cp_decl_stamps`): by its stamp;
- the entity is imported: by its module number (`get_importing_module`)
  against the module count of the mark;
- the declaration has a stamp because it was hidden and revealed by a
  namespace-scope declaration (`do_pushdecl`, both "unhiding" paths,
  `cp_note_revealed_decl`): by its stamp;
- otherwise by `DECL_UID`. A redeclaration merges into the first
  declaration and keeps its uid; a non-function using-declaration and a
  using-directive are `USING_DECL`s with uids of their own. Namespace-
  scope using-directives are filtered in `search_usings` and
  `queue_namespace` (`queue_usings (..., namespace_p)`); block-scope ones
  are not.

An overload set with some members filtered out is rebuilt with
`ovl_make`. The "macro declared after the template" diagnostic: where the
filtered lookup of a region finds no raw-token macro, an unfiltered
lookup that finds one at namespace scope gives the error (the earlier
source-location check stays for regions without a mark).

Modules. `cp_raw_macro_fn_p` recognizes `std::meta::token_sequence`
parameters by name and context, and the conversion of a macro's result
falls back to the parameter type, so that an importer that does not
include `<meta>` (the class is only reachable) can expand the macros of a
module's templates; the lookups of `token_sequence` use
`LOOK_want::ANY_REACHABLE`.

**R4** (`parser.cc`). `cp_splice_macro_bang` recognizes `[: ... :] !
bracket` on raw tokens (nested splices and brackets balanced; a `;` at
depth 0 or an unbalanced closer ends the scan). `cp_parser_splice_macro`
accepts a `[:` token, `cp_parser_receiver_macro_p` accepts it after `.`
and `->`, and `cp_parser_receiver_macro_in_place` (statement position)
treats `x.[: M :]!(...)` as a raw-token call. `cp_parser_macro_call`
hands the splice form to `cp_parser_splice_macro_call`: the
constant-expression is parsed, then `!` and the arguments as tokens; a
value- or type-dependent operand is known in a region
(`cp_region_known_expr`) or waits (entry with `splice_p`, the operand in
`fns`, streamed as flag bit 7); `cp_splice_macro_fn` evaluates the
operand, takes a single function, maps an annotated expression macro to
its implementation and requires the raw-token shape
(`cp_raw_macro_fn_p`); `cp_macro_evaluate` then runs it.

`C::m!()`: in `cp_parser_macro_call`, a class scope without an object
(`class_scope_p`) is not looked into; the class (known in a region by
`cp_region_known_type`) gives its friend macros through
`cp_macro_friend_macros`; a dependent class waits (an entry with
`raw_args_p`, `qual_class`); `cp_macro_expr_instantiate` takes the
friend macros of the substituted class; `cp_macro_expr_select` selects
among friend expression macros without an object (`member_fns`, no ADL).

**R6** (`parser.cc`, `tree.cc`). Superseded 2026-12-04 by
`cp_parser_macro_declaration` and the internal attribute `macro ` (see
"Operator macro declarations; the annotation removed 2026-12-04"); the
form is a `macro_form` (`MACRO_FORM_RECEIVER` 1, `MACRO_FORM_PLAIN` 2,
`MACRO_FORM_OPERATOR` 3) read by `macro_expr_form`. `cp_macro_filter_form` drops the
declarations of the other form from the candidates (plain call: form 1;
receiver call: form 2), after ADL too; if nothing is left the error names
the other call form. `cp_macro_reflection_operand` (both name branches
of `cp_parser_reflect_expression`) maps a name whose declarations include
a form-1/2 macro to its implementation, and rejects a name with more than
one declaration.

**Interface for other code** (`cp-tree.h`). The mark is usable outside of
the macro code, for any tokens parsed at an instantiation that should see
the names of their definition point (planned: decorator hooks that
replace a class template specialization at instantiation):

    cp_lookup_mark m = cp_lookup_mark_take ();   // where the code is written
    ...
    {
      cp_lookup_mark_scope s (m);                // at the instantiation
      /* parse the tokens, e.g. cp_late_parse_expression (...) */
    }

The scope limits unqualified and namespace-qualified lookups made at the
instantiation level current when it is entered; `cp_lookup_mark_take`
inside an active scope returns that scope's mark. A mark is only
meaningful in the translation unit that took it (not streamed; a mark
with uid 0 limits nothing).

### 3. Accepted deviations from hand-written two-phase lookup

In a deferred region, compared with the same code written by hand in the
template:

1. Argument-dependent lookup is done at the instantiation for every call,
   also for calls that do not depend on a template parameter.
2. Unqualified names are not looked up in dependent base classes as such;
   `typename` and `template` are not required (the region is parsed with
   the template arguments known for the macro calls in it).
3. Default arguments and other properties added by redeclarations after
   the region start are seen; explicit and partial specializations
   declared after it are used.
4. Diagnostics of code in the region are given at each instantiation and
   not at the definition; a template that is never instantiated gets
   none (also for errors that do not depend on a template argument).
5. Implicit lambda captures are approximated from the tokens of the
   region (KNOWN_ISSUES 505).
6. In an importer, a region of a module's template is parsed without the
   limit to its definition point (KNOWN_ISSUES 500).

### 4. Decisions taken where the brief said "decide" or was silent

- Token sequence variables (`name!`) count as macro calls (they splice
  tokens): they start a region too.
- Operator macros selected in a block of a templated function start a
  region; with operands that do not depend on a template parameter
  outside of a block they are still expanded at the definition (no
  lexical marker; KNOWN_ISSUES 507).
- Expansion statements in non-template functions are not templates for
  rule R1 (KNOWN_ISSUES 506).
- An expression macro outside of a block waits through the existing
  dependent-call path (arguments parsed, selection again at the
  instantiation) so that mangling and the parse cache stay as for
  dependent calls; a raw-token macro waits with its tokens.
- Namespace-qualified names are limited like unqualified ones (they are
  bound at the definition in hand-written code; the fallback lookup of a
  macro name through the enclosing namespaces is qualified).
- Mark at the first macro call of the statement (no namespace-scope
  declaration can occur between the start of the statement and the
  call).
- Regions of an imported template: not limited; documented, not fixed
  (the mark is a position in another translation unit).
- `[: M :]!` needs a bracket; `M` may designate an annotated expression
  macro (its implementation is used) and a raw-token macro; anything else
  is "the reflection does not designate a macro".
- `C::m!()` for a class `C` means the friend macros of `C` (it found
  nothing before); this is what gives `P::m!()` a meaning.
- New declaration syntax: at class scope always a friend; in a block an
  error; overloaded `^^name` is an error; one parameter list cannot be
  both forms (the later declaration's form wins silently; KNOWN_ISSUES
  510); the implementation tokens are copied as written after `^^`.
- (2026-12-04: the form is the second argument of the internal `macro `
  attribute; `std::meta::macro_expr` is removed.)
- `std::meta::token_sequence` is recognized by name and context in macro
  signatures (importers without `<meta>`).

### 5. What the declaration-producing macros at class and namespace scope do

Unchanged: a macro call at the start of a member-declaration of a class
template, at the start of a namespace-scope declaration, or in a
decl-specifier-seq after a template-head is expanded where it is written,
when the class template or template declaration is parsed (names looked
up there, diagnostics there, once). Inside a local class of a function
template it is part of a statement of the block and so waits with the
region.

### 6. Tests

New: `token-injection/templates-wait-1.C` (R1: plain, paired braces,
operator macro, token sequence variable, member function, default member
initializer, default argument, variable template, generic lambda,
implicit captures, dependent token sequence variable),
`templates-wait-neg.C`, `templates-lookup-1.C` (R2: the required
`g(long)`/`g(int)` case returns 1, ADL after the template, qualified
names, redeclaration, using-declaration and using-directive after,
revealed friend, rest of the block, builtin, friend of a class template
specialization), `templates-lookup-neg.C`, `macro-call-splice.C`,
`macro-call-splice-neg.C`, `macro-call-dependent-scope.C` (R4),
`macro-decl-syntax.C`, `macro-decl-syntax-neg.C` (R6),
`bracket-rule-1.C` (R5: pairs in deferred regions, nested, parentheses,
with a dependent receiver); `modules/tokseq-10_a.C`, `tokseq-10_b.C`
(module interface and importer without `<meta>`).

Ported to the new declaration syntax: `macro-expr-basic.C`,
`macro-expr-dependent.C`, `receiver-macros-only.C`; the other
`macro-expr-*.C` keep the annotation form.

Expectations changed: `expansion-context-deferral.C` (every expansion in
a function body is at the instantiation: the context is the
specialization), `macro-expr-dependent.C` (no error for an uninstantiated
template; `uses_helper`/`uses_helper2` give 2: `helper(int)` is declared
after the template), `seq-var-neg.C` (the dependent `local!` is no error
unless instantiated; it now works), `template-exit-fwd-in-template.C`
and `template-macro-in-template.C` (no errors for uninstantiated
templates; `uses_helper` stays 1, now by the lookup mark;
`dependent_callee<Lib>()` works), `receiver-lookup.C` (`Own::half!()`
finds the friend macro; its expansion without a receiver is the error). `friend-macro-neg.C`: `S::raw!()` (a static member
with the macro shape) is now "S has no friend macro named raw" in addition
to the member-function error of the unqualified call.

### 7. Module findings (part 2)

Function template with a deferred region in a module interface,
instantiated by an importer (`modules/tokseq-10`):

| region uses | before this round | after |
|---|---|---|
| (a) exported name | works if the importer includes `<meta>`; without it the macros are not recognized (`token_sequence` not visible) | works, also without `<meta>` |
| (b) name with module linkage | as (a) (GCC's instantiation context of the defining module makes it visible) | works |
| (c) macro of the module, not exported / exported | as (a) | works |
| (d) call not depending on a template parameter | expanded in the module (worked) | waits, works also without `<meta>` |
| (e) a function of the module declared after the template | (not tested) | seen in the importer: deviation, KNOWN_ISSUES 500 |

KNOWN_ISSUES 500-513.


## Decorators run in the order written

Branch `decorator-order` on `7df893906eb` (user decision 续二十九; it
replaces "the decorator nearest the declaration runs first"). Test:
`decorators/order.C` (a log class per case, annotated by each decorator and
hook with its number).

`@a @b @c D` runs a, then b, then c, for every kind of decorated
declaration: a class at `}`, a function declaration or definition, a
variable, members (data members, member functions, nested classes), a
class, function or variable template decorated before its template-head,
the decorators after a template-head that run per specialization (class
templates, function templates, members of class templates), decorator
macros, and (after the merge of mainline `f78fd35544d`) namespaces and
namespace aliases (`cp_decorated_namespace`: the decorators run after the
namespace definition, through `cp_decorators_run` like the others).

Where it is decided: `cp_parser_decorators` returns the decorators in
written order (it used to reverse them), and
`cp_decorators_expand_macros` keeps that order (an expansion takes the
place of its macro, recursively). Every consumer already ran the vector
from index 0: `cp_decorators_run`, `cp_decorated_class_open` (class
template specializations), `cp_decorated_spec_used` (function and variable
template specializations), `cp_run_template_member_decorators`, the
registration of decorated templates. So nothing else changed in the
code.

| Point | Order |
|---|---|
| Decorators | written order |
| Decorator macros | expanded first, in written order, before any metafunction decorator of the declaration runs (their `queue_injection` effects take place then); the resulting metafunction decorators run in written order with the expansion in place of the macro (`@a @m @c` with m giving `@x @y`: a, x, y, c) |
| Hooks of one declaration | in the order the decorators that queued them ran, within one result the order of its `with_next` chain. This was already the rule ("in the order they were attached"); it now follows written order |
| on_finalize, on_definition, define_outside | one list per declaration in attachment order, interleaved by kind (`@h1 @h2` each returning on_finalize f, on_definition g: f1, g1, f2, g2) |
| on_class_completing | the class's work queue: the members' hooks (declaration order), then the class's own decorators' hooks in attachment order |
| on_derived, on_instantiation | appended to the base's / template's list in attachment order and run in that order on each derived class / specialization |
| replace (`@a @b @c D`, b replaces D by D') | a has run on D (its queued operations go to D', applied before D''s decorators run); then the decorators written in the replacement tokens, in written order; then c (and any later ones) on D'. So a's hooks come first, then those of D''s own decorators, then c's |
| discard | unchanged: the last step, after all the queued work |

Not achievable in written order: nothing among the listed kinds. The one
place that is not strictly interleaved is the macro model above (all macro
expansions of a declaration happen before its metafunction decorators
run); that is how decorator macros work (expansion, then application), not
a consequence of the order.

Tests whose expectations depended on the order (found by running the
suites; all in decorators unless named otherwise): the decorator stacks
were written in the new order, the expectations kept, in token-injection
`remove-annotation.C`, modules `tokseq-3_a.C` and `tokseq-3_b.C`
(`@add_z @count`), `annotations-survive.C`, `chain-replace.C`, `chain.C` (F, I),
`decorator-macro.C`, `decorator-result-replace.C`, `decorator-result.C`,
`exit-chain.C`, `mangle.h`, `merge6-annotate-redefine.C`,
`merge6-remove-annotation.C`, `on-finalize-order.C`,
`open-entity-class.C`, `queue-injection-result.C`,
`remove-annotation-value.C`, `replace-discard.C`, `scopes.C`,
`template.C`; the expectations changed (they record the order) in
`exit-order.C`, `chain.C` (C, D: `@add_extra @count` sees 3),
`set-body-wrap.C` (`@mark_a @mark_b f`: b's statement is outermost);
`replace-chain.C` rewritten with the roles of a and c swapped so that it
follows the model above.

## Specializations of decorated templates

Branch `decorator-order` (user decision 续三十一, replacing 续三十's "no
specializations of a decorated template"). Tests:
`decorators/explicit-spec.C`, `decorators/partial-spec-neg.C`; changed:
`decorators/neg-forms.C` (its decorated partial specialization is now the
error).

| Case | Behaviour |
|---|---|
| Explicit (full) specialization of a decorated class, function or variable template | an entity of its own: none of the primary's decorators (before or after the template-head), metafunctions or hooks (on_instantiation, the decorators of its members) run for it. This was already so: a class explicit specialization is not instantiated (`cp_decorated_class_open` is not called), `cp_decorated_info` takes only implicit instantiations of function and variable templates; the tests now record it |
| Its own decorators | run on it as on a class, function or variable that is not a template, written before `template <>` (as before: `cp_parser_decorated_declaration_1`) or after it. After it, a class took them already (`spec_decorators`, at its closing brace); a function or variable now does too: `cp_parser_single_declaration` leaves them in `decorator_pending_decl` for `cp_parser_init_declarator` / the function definition (before, they were registered as per-specialization decorators of a template and refused: "decorators on this kind of template are not implemented yet"). Error if nothing took them: "a decorated explicit specialization must declare a class, a function or a variable" |
| Explicit specialization of a member template | the member template's decorators do not run for it |
| Explicit specialization of a member function of a class template | not independent: KNOWN_ISSUES 520 |
| replace / discard from an explicit specialization's decorator | refused by the existing checks (KNOWN_ISSUES 521) |
| Partial specialization of a decorated class template (decorators before or after the primary's template-head, on_instantiation metafunctions) | error at the partial specialization: "partial specializations of a decorated template are not supported yet", with a note "'X' is decorated" at the decoration. Checked when the partial specialization is declared (`cp_decorated_check_partial`, after `shadow_tag`, so also for one that is only declared) and when the primary is decorated after it (`cp_decorated_check_partials` over `DECL_TEMPLATE_SPECIALIZATIONS`); each partial specialization once. Before, the primary's on_instantiation metafunctions ran on the instantiations of a partial specialization |
| Decorators written on a partial specialization | error "decorators on a partial specialization are not supported yet": after its template-head (`cp_parser_single_declaration`, not registered) or before it (`cp_decorators_run`, not run) |
| Unaffected | templates without decorators (also one whose only decorators are on its members: a partial specialization has its own members), explicit instantiation (the primary's decorators run, as for an implicit instantiation) |

Decorated before the template-head: `cp_decorators_run` records the
primary class template in `decorated_whole_templates` (a GC root, not
streamed: KNOWN_ISSUES 522); `cp_decorated_class_template_decorated_p`
also looks at `decorated_on_instantiation` and `decorated_class_specs`.
A partial specialization is a class whose template arguments are
dependent (`cp_partial_spec_type_p`).

KNOWN_ISSUES 520-523.

## Replace at instantiation

User decision of 2026-12-02 (`recon/milestones-r1.md` 续三十二, with 续三十一
for function templates). Branch `inst-replace` on mainline `809db572727`,
merged with `32056e28817` (decorators run in the order written; explicit
specializations independent; partial specializations of decorated
templates refused). The specification comes first, without reference to GCC; then the GCC
implementation.

### 1. Specification

**I1. A class template specialization can be replaced when it is
instantiated.** Two kinds of metafunction run on a specialization of a
class template while it is implicitly instantiated: an `on_instantiation`
metafunction attached by a decorator of the template (written before the
template-head; it runs once, on the template), and a decorator written
after the template-head. Both receive the reflection of the specialization
and may return `replace(tokens)`. The tokens then define this
specialization instead of the class of the template.

- *What the hook sees.* The specialization as the template defines it: its
  members have been instantiated, the decorators of its members and the
  metafunctions before this one have run (as without replace). The replace
  then discards that definition: the members (and the classes nested in
  it), the friend functions first declared in it, its bases and its
  attributes except annotations. So the class of the template must be
  instantiable for those arguments: its errors are reported even if a hook
  replaces it. By design (user, 2026-12-02; KNOWN_ISSUES 540).
- *Form of the tokens.* Exactly one class definition:

      decorators(opt) class-key attribute-specifier-seq(opt) Name class-virt-specifier(opt) base-clause(opt) { member-specification } ;

  `Name` is the identifier of the template (not a template-id). Nothing may
  follow the `;`; other declarations belong in `define_outside`.
- *class-key.* `struct` and `class` give the default access of the members
  and bases, as for any class definition; the template's class-key does not
  matter. A union template must be replaced by a `union`, a class template
  by a `struct` or `class` (the kind of the type cannot change).
- *Attributes, `final`, bases.* Those of the tokens; none is inherited from
  the template. Annotations the specialization has when it is replaced (the
  template's, those added by `annotate` in the metafunctions that ran) are
  kept: annotations survive replacement.
- *Names in the tokens.* `Name` (the injected-class-name) names the
  specialization, and so does `Name<args>` with its own arguments; the
  template parameters name the arguments (types, values, templates). The
  other names follow I4.
- *Effect.* As if an explicit specialization with that definition had been
  written at the point where the specialization is first needed. Nothing
  can have used its definition before (it was at most used as an incomplete
  type), so the rule that a declaration is not changed after something
  depends on it holds. Its members are those of the tokens; code elsewhere
  that uses the specialization (other templates included) sees them.
  `sizeof`, explicit instantiation (`template struct Box<int>;`, which
  defines the member functions of the replacement), conversions and so on
  behave as for an explicit specialization.
- *What runs after it.* The decorators written before the class-key of the
  tokens run on the new definition (as decorators after the template-head),
  then the decorators after the template-head and the `on_instantiation`
  metafunctions of the template that had not run yet, then the work queue
  of the class. The operations chained to the `replace` in the same result
  (`define_outside`, `on_finalize`, `on_definition`, `on_class_completing`)
  apply to the new definition; `add_members`, `discard` or a second
  `replace` in the same result are errors. What the metafunctions that ran
  before queued for the final class (`on_finalize`, `on_definition`,
  `define_outside`) stays; what the decorators of the old members queued,
  and the `on_class_completing` queued for the old definition, are dropped.
- *Recursion.* Parsing a replacement may instantiate other specializations
  of the same template, which may be replaced in turn. A replacement whose
  decorators replace it again, directly or not, more than 256 times in a
  row is an error ("'replace' replaced 'Box<int>' more than 256 times in a
  row").
- *No discard.* A specialization is not a bound name: `discard()` from such
  a metafunction is an error.
- *Explicit and partial specializations.* An explicit specialization
  written by the user is an independent entity and runs none of the
  template's metafunctions (续三十一). Partial specializations of decorated
  templates are not supported.

**I2. A member of a class template can be replaced or discarded while its
class is instantiated.** A decorator on a member of a class template runs
on that member of each specialization while the specialization is
instantiated. It may return

- `replace(tokens)`: the member is discarded and the tokens are parsed as
  member declarations of the specialization. The first declaration must
  declare a member of the same name and kind (as for non-templates); it
  takes the place of the old member (declaration order, layout of data
  members, `members_of`) and its access. The decorators of the member that
  had not run go to the new member; the rest of the tokens are ordinary
  members, after it.
- `discard()`: after all the work queued for the member, when the
  specialization is complete, the name of the member is unbound in that
  specialization (as for a member of a non-template class: a non-static
  data member keeps its storage, `members_of` still lists it).

Other specializations are not affected.

**I3. Function templates and variable templates: unchanged.** A function
template can be replaced only as the template, by a decorator before the
template-head, at its first declaration. A decorator after the
template-head runs on each specialization when it is first used; there
only the body can change (`set_body`; for a variable template the
initializer, `set_initializer`). `replace` or `discard` from it is an
error that says so.

**I4. Names in tokens given at an instantiation.** In the tokens that the
decorators and hooks of a class template give for one of its
specializations (a replacing class definition, a replacing member,
`add_members`, `define_outside`) and in what is parsed later from them
(member function bodies, default arguments, default member initializers):

- unqualified names and names qualified by a namespace are looked up as of
  the point of definition of the template, which is the end of its
  declaration including what the `define_outside` of its own decorators
  declared; declarations a namespace receives after that point are not
  found;
- argument-dependent lookup is done at the instantiation;
- class scope (the members of the specialization, its bases) is not
  limited; the template parameters are names of the arguments;
- an entity that only the author of the metafunction can see (declared
  after the template, before the metafunction) is put into the tokens as
  the interpolation of its reflection, `\(^^lib::detail::helper)(1)`: the
  reflection is resolved where the metafunction is written, so no lookup
  happens at the instantiation. This works for functions, types, variables
  and templates.

The rules of "Macros in templates (round 3)", R2, apply in detail
(redeclarations, using-declarations, revealed friends, imports).

**I5. Consequences.**

1. Member function bodies in tokens given at an instantiation are parsed
   when the function is first needed (odr-used, needed for constant
   evaluation or return type deduction, an explicit instantiation of the
   class), as decided for injected members on 2026-12-01; an unused member
   function with an error in its body gives no diagnostic. Default
   arguments, default member initializers, bodies of friend functions are
   parsed when the specialization is complete. In both cases the names
   follow I4. (The members of the template itself are instantiated on use
   in the same way.)
2. A namespace-scope entity declared by `define_outside` of a
   per-specialization metafunction is declared at that instantiation,
   after the point of definition of the template. Tokens given for other
   specializations do not find it by its name; use it through
   argument-dependent lookup (a function with a parameter of the
   specialization's type) or a reflection. Ordinary code after the
   instantiation finds it as usual.
3. A class that was only declared at the point of definition of the
   template and is defined before the instantiation is complete in the
   tokens (lookup finds the declaration; completeness is that of the
   class).

**I6. Modules.** A decorated class template in a module interface,
instantiated in an importer: the hooks run in the importer and `replace`
of the specialization and of members works. The tokens are parsed there
without the limit of I4 (the point of definition is a position in the
module's translation unit): the importer's own declarations and the
module's declarations after the template are found; names with module
linkage are found (as for deferred macro regions, KNOWN_ISSUES 500). The
importer must include `<meta>` when the metafunctions call `std::meta`
functions that return vectors (KNOWN_ISSUES 543).

### 2. Implementation (`cp/parser.cc` unless said)

**Where it runs.** `instantiate_class_template` (`pt.cc`) calls
`cp_decorated_class_open` after it has made the members of the
specialization and before `finish_struct_1`, with the class scope pushed
and the injection parser of the instantiation set up
(`cp_begin_class_instantiation_injection`, template parameter names bound
in a block scope around the class). `cp_decorated_class_open` now runs the
decorators after the template-head and the `on_instantiation`
metafunctions as one list of steps (kind 0 a decorator to substitute with
the arguments, 1 a decorator written in a replacement, 2 a hook); a
`replace` among the operations of a step calls
`cp_replace_specialization` and inserts the decorators the tokens wrote
after the current step. It returns whether the specialization was
replaced; `instantiate_class_template` then forgets the members with
attribute `used` it had collected.

**The snapshot.** For a specialization of a decorated template
(`cp_decorated_class_template_p`) `instantiate_class_template` calls
`cp_decorated_spec_snapshot` before it copies anything from the pattern:
a `copy_type` of the specialization (with its own `lang_type`), kept in
`decorated_spec_snapshots` while the specialization is open.
`cp_restore_spec_snapshot` copies the `lang_type` back (keeping
`CLASSTYPE_BEFRIENDING_CLASSES` and `TYPE_BEING_DEFINED`), the language
flags, `TYPE_NEEDS_CONSTRUCTING`, `TYPE_FINAL_P`, packing and alignment,
clears `TYPE_BINFO` and keeps only the annotations of `TYPE_ATTRIBUTES`.

**`cp_replace_specialization`.**
1. `cp_discard_specialization_members` (`reflect.cc`): `discard_members`
   and `discard_friends` as for a replaced class (recorded as removed, so
   late-parsed parts of members that `add_members` gave earlier are not
   parsed; hidden friends unbound), then every member but the
   injected-class-name is taken out with `remove_class_member` (member
   vector, special member flags, class bindings), the friend lists are
   cleared.
2. `popclass` (and `invalidate_class_lookup_cache` when the class level of
   the specialization is the cached one), then the snapshot.
3. The tokens are materialized and parsed with the injection parser of the
   instantiation: decorators, class-key, attributes, the name, the
   class-virt-specifier, the base-clause (outside the class scope, as in a
   class-head), `xref_basetypes`, the attributes, `pushclass`, the
   member-specification (`cp_parser_member_specification_opt`, as for
   `add_members` at an instantiation), `}` and `;`. On an error in the head
   the class stays empty; the class scope is pushed again in any case.

**Members.** `cp_run_template_member_decorators`: a `replace` calls
`cp_replace_template_member`, which finds the neighbours of the member in
`TYPE_FIELDS` (reversed while the class is open), discards it with
`cp_replace_discard` (uid mark 0: no "declared before" check), parses the
tokens with `cp_inject_into_class_instantiation` with the member's access,
checks the first new member (`cp_replace_kind`, `cp_replace_name`) and
moves the new members between the old neighbours. The remaining
decorators run on the new member. A `discard` becomes a kind-11 entry of
the member's operations (with the `define_outside` of its result);
`cp_metaclass_run_thens` accepts
it for a member of a specialization (still an error for a specialization)
and queues it on `pending_discards`; `cp_decorated_class_instantiated`
runs `cp_run_pending_discards` unless the fin queue is being drained (which
does it at its end).

**Lookup mark.** `decorated_template_marks` maps the most general template
to a `cp_lookup_mark` (`cp_lookup_mark_take`). `cp_template_mark_note`
takes it when work for specializations is registered:
`cp_decorated_add_on_instantiation`, the registration of the decorators
after the template-head (`decorated_class_specs`), of a decorated member
(`cp_decorated_register_template_member`), and again at the end of
`cp_metaclass_run_thens` for a template that has a mark (after the
`define_outside` of its own decorators). The latest point counts.
`cp_spec_mark` reads it for a specialization (uid 0, no limit, for an
imported template). `cp_decorated_class_open` and
`cp_decorated_class_instantiated` run under `cp_lookup_mark_scope`; the
mark is also stored in the injection parser frame (`mark_uid`,
`mark_modules`, `parser.h`), and `cp_end_class_instantiation_injection`
(late pass) and `cp_maybe_parse_injected_body` (lazy bodies; the mark is
recorded with the function in `lazy_injected_bodies`) set it. The scope
limits lookups at the instantiation level of the class only; what the
parse instantiates is not limited.

**Diagnostics.** `cp_decorator_apply_open`: `replace`/`discard` from a
decorator after the template-head of a function or variable template
(`cp_decorated_spec_p`) gets "'replace' does not apply to 'int g(T) [with
T = int]', a specialization of a function template: at its instantiation
only its body can change ('set_body'); to replace the template itself,
return 'replace' from a decorator before its template-head";
`cp_decorated_class_open`: "'discard' does not apply to 'D<int>': a
specialization of a class template is not a bound name ('replace' can
define it differently)". Errors in the head of the tokens are reported at
the tokens.

**Modules.** `cp_metaclass_apply_ops_1` takes `std::meta::decorator_result`
from the return type of the metafunction when lookup does not find it (an
importer without `<meta>`); `cp_decorator_result_type` looks with
`ANY_REACHABLE`. The hooks were already streamed with the class
(`cp_module_class_side_data`).

**Dump.** `-fdump-lang-injection` records `replace` with the extra text
"specialization" for a replaced specialization, `replace` for a replaced
member.

### 3. Decisions taken where the brief said "decide" or was silent

| Point | Choice |
|---|---|
| Form of the tokens | one class definition named like the template (identifier, not a template-id); decorators allowed before the class-key; nothing after the `;` |
| Base-clause, attributes, `final`, class-key | those of the tokens, nothing inherited; struct/class free, union only for a union template; annotations kept |
| Order of hooks around a replace | the hook sees the instantiated template class; after the replace: decorators of the tokens, then the template's decorators/hooks that had not run, then the work queue |
| Queued work | class-level `on_finalize`/`on_definition`/`define_outside` stay; work of old members and `on_class_completing` for the old definition dropped |
| Point of the lookup mark | the end of the template's declaration, after the `define_outside` of its own decorators (latest registration point) |
| Scope of the mark | all tokens given by decorators/hooks of a class template for its specializations, also `add_members` (changed: it used to look up at the instantiation) and per-specialization `define_outside`; not consteval blocks (M6, unchanged) |
| Member function bodies | parsed at first use (earlier user decision of 2026-12-01, "Lazy bodies"); the brief's "at the instantiation" is not what is implemented |
| Position of a replacing member | the place of the old member |
| Member discard | the last step after the specialization is complete, as for non-templates |
| 256 limit | for a replacement whose decorators replace it again (the hooks of the template do not run twice on one specialization) |

### 4. Tests

`decorators/inst-replace-class.C` (different members per argument, an
empty specialization, a base class and the template parameter, class-key,
attributes, `final`, members used from other templates, `sizeof`/`alignof`
right after), `inst-replace-recursion.C` (recursive replacement,
injected-class-name and `Box<N>` in the tokens), `inst-replace-member.C`
(member replace and discard, position), `inst-replace-lookup.C` and
`inst-replace-lookup-neg.C` (I4: a function, a type, a variable and a
template declared after the template, by reflection and by name; ADL;
`add_members`), `inst-replace-incomplete.C` (incomplete uses before,
explicit instantiation, a decorator after the template-head),
`inst-replace-consequences.C` (I5: an unused body is not checked,
`define_outside` and ADL), `inst-replace-order.C` (what runs after a
replace, annotations), `inst-replace-neg.C` (discard of a specialization,
malformed tokens, combination, the 256 limit, a member of another kind,
function templates); `modules/tokseq-11_a.C`, `tokseq-11_b.C`.
Expectations changed: `replace-neg.C` (a member decorator of a class
template may replace now), `discard-class-neg.C`,
`neg-templates-replace.C` (messages). Function templates replaced as the
template and `set_body` per specialization: existing `replace-function.C`,
`set-body-templates.C`.

KNOWN_ISSUES 540-548; 445 resolved in part.

## Adversarial round 1: rules

Branch `adv-fixes` on `decorator-order` (user decisions of 2026-12-02 on
the findings of `recon/adversarial-r1.md`: 11 implementation bugs, 13
rules). Tests: `decorators/adv-*.C`, `decorators/explicit-spec-member.C`.
Expectations changed: `discard-class-neg.C` (rule 13: a reflection of a
discarded class may be spliced; rule 7: a non-static data member cannot
be discarded), `neg-forms.C` (enumerations may be decorated; bug 8 message
for static_assert), `neg-templates-replace.C` (rule 4: a function template
replaced by a function).

| Rule | Behaviour | Where |
|---|---|---|
| 1 | A discarded entity keeps existing with internal linkage and a symbol name of its own: the ABI tag `discardedN` (N counts the discards of the translation unit), e.g. `_Z1hB10discarded1v`, `ih[abi:discarded1]()`. A later entity of the same name is another one; what was generated for the old one (calls, an alias, objects, its vtable and key function) keeps referring to it. Bugs 1, 2 (ICE in `symtab_node::verify`, two definitions of one symbol) | `cp_discard_symbols` (decl2.cc), called by `cp_discard_unbind` when the name is unbound; `get_abi_tags` (mangle.cc) asks `cp_discard_abi_tag` |
| 2 | A discarded variable that something odr-uses (`DECL_ODR_USED`; reflecting it does not count) is emitted and initialized as usual, with internal linkage; one that nothing uses is neither (as before). Bug 3 | `cp_discarded_vars_finish` at the start of each round of `c_parse_final_cleanups` |
| 3 | Members added to a complete class (on_finalize, on_definition) only get names that are new to the class and its bases: no new overload of a member, no member that hides one of a base ("cannot add 'f' to the complete class 'C': 'f' is already declared in it" / "it would hide ... of its base"). Members added by the same addition do not count (two overloads of a new name at once are fine). All define_outside results of a declaration run after its on_finalize metafunctions (also those returned by an on_finalize metafunction) | `cp_complete_class_addition_ok` (lookup in the class and its bases, `DECL_UID` below `complete_addition_uid`); `cp_metaclass_run_thens` collects the define_outside and runs them after its queue |
| 4 | replace keeps one entry of the fixed list class (class or struct), union, enumeration, function, variable, alias, concept, namespace; a template of one of them is a kind of its own (function template, variable template, class template, alias template); a member stays static or non-static (a non-static data member is a non-static variable). The diagnostic says both kinds: "'U0' is a class; the replacement declares a union" | `cp_replace_kind`, `cp_replace_kind_name` |
| 5 | A discard by an earlier decorator goes to the replacement of a later decorator's replace, as the queued hooks do (a kind-11 entry in `replace_hooks`); it survives chains of replaces | `cp_decorators_run` |
| 6 | Replaced by three rules (user, 2026-12-03). **6a** discard and replace only at the first declaration of the entity (a replace of a first declaration without a body stays valid). **6b** set_body / set_initializer give the declaration they are written on its body / initializer: on a definition they wrap or override what is written; on a declaration that has no definition yet they supply one (a namespace-scope function declaration: the body is parsed as its definition at the end of the declaration, `cp_set_body_define`; a member function declared in its class; a variable declared `extern`, which becomes the definition); a later hand-written definition is an ordinary redefinition error (`body given by 'set_body' here`). Default arguments added by a later declaration stay valid. Bug 5 (`@si extern int v2; int v2 = 2;` gave 42) is now a redefinition error. A static data member declared in its class without `inline` keeps the error of set_initializer (supplying an in-class initializer would make it an inline variable). **6c** members are added to a class only by the decorators of its definition: from a decorator of a declaration that only declares it, add_members (and queue_injection into it) and on_finalize are errors at that declaration, and an on_definition metafunction it queued may not add members when the class is defined (it may still define_outside or annotate) | `cp_discard_allowed_p`, `cp_replace_discard`; `cp_set_body_kind` (kind 5), `cp_set_body_define`, `cp_parser_init_declarator` (clears `DECL_EXTERNAL`); `cp_decorator_apply_open`, `cp_metaclass_run_thens` (on_definition from such a declaration is kind 12) |
| 7 | Not discardable, error at the decorator: non-static data members, virtual functions (also implicitly virtual overriders and destructors), anonymous unions, namespaces, explicit specializations. Discarding an unscoped enumeration unbinds its enumerators too (namespace scope and complete classes; a class being defined already did). Bugs 6, 7, 11. Decorators on enumerations are now accepted (they were "not implemented yet") | `cp_discard_allowed_p`, `unbind_entity`, `cp_decorated_new_entity` |
| 8 | Access-specifiers in the tokens of a member's replacement apply to what follows them in the tokens; the access is restored after the tokens. The tokens may begin with access-specifiers (`replace(^^{ public: int a; })`). Bug 4 | `cp_parse_replacement` |
| 9 | What may be added to a complete class: non-virtual member functions that are not special (conversion functions too, now also the first one; operator= other than copy and move), static data members, nested types, aliases, member templates (not constructor templates). Everything else is an error at the member: constructors, destructors, copy and move assignment, virtual functions and overriders, non-static data members (also anonymous unions), using-declarations. Hidden friends and friend declarations are allowed (user, 2026-12-03: hidden friends are among what may be added to a class) | `cp_complete_class_addition_ok`, `find_member_slot` (name-lookup.cc) installs the conversion-function marker in a complete class |
| 10 | Chains of declarations generated by decorators have a depth limit: `-finjection-depth=N` (default 256, like `-ftemplate-depth=`): "declarations generated by decorators nested more than 256 deep (use '-finjection-depth=' to increase the maximum)". The tokens of a define_outside and members added to a class are one level deeper than the declaration whose decorator produced them; each fin-queue entry and pending discard records its level. Bug 9; also fixes KNOWN_ISSUES 448 | `decorator_gen_depth`, `cp_injection_depth_ok`, `cp_decorator_define_outside`, `cp_decorator_outside`, `cp_open_class_add_members`, `cp_inject_into_named_class` |
| 11 | at_runtime registered by the decorators of members of a replaced class (also of nested classes) is dropped with the class; that of the class's own decorators stays (it ran on the old declaration, like hooks that transfer). Bug 10 | `cp_queue_at_runtime` records `cp_decorator_owner`, `cp_at_runtime_dropped_p` |
| 12 | define_outside (without an explicit namespace) from the decorators of a declaration at block scope (a local class, a local variable, a member of a local class), also queue_injection from their on_finalize, is parsed as statements in the enclosing block after that declaration; a function cannot be defined there (the usual error). Inside a decorated function definition the queue is held until its end: a block-scope declaration runs its own entries at its end (`cp_fin_drain_block`) | `cp_decorator_outside`, `cp_block_scope_entity_p` |
| 13 | A discarded entity still exists: a reflection of it may be spliced and queried; `members_of` (class and namespace) and the queries built on it no longer list it (KNOWN_ISSUES 449 fixed, 451 changed). A replaced entity (and the members of a replaced class) no longer exists: every metafunction except `display_string_of` / `u8display_string_of` is an error ("'identifier_of' applied to a reflection of 'struct R', which was replaced; only '==' and 'display_string_of' apply to it"); splices stay errors ("was removed") | `discarded_entities` (reflect.cc, separate from `removed_entities`), `cp_discarded_p`, `cp_check_replaced_query` in `process_metafunction`, `class_members_of`, `namespace_members_of`, `lookup_member` |
| bug 8 | A using-declaration, using-directive, using-enum-declaration, explicit instantiation or static_assert-declaration that is decorated gets "a using-declaration cannot be decorated: it introduces a name, it does not declare an entity" etc.; as the first declaration of the tokens of a replace (also a friend declaration): "the tokens of 'replace' must begin with a declaration of 'g' of the same kind" with the note "they begin with a using-declaration, which does not declare 'g'" | `cp_decorated_no_entity_form`, `replace_first_form` |
| merge | The member replace and discard per specialization of mainline (Replace at instantiation) follow rules 4 (`cp_replace_template_member` uses the new kinds and the kind note) and 7 (`cp_run_template_member_decorators` calls `cp_discard_allowed_p`); a member replaced per specialization is recorded as removed, so rule 13 holds for it | |
| 520 | An explicit specialization of a member of a class template is an entity of its own: the member decorators of a class instantiated while the declarator of an explicit specialization is parsed wait until the end of that declaration and do not run on the member it specialized | `cp_defer_member_decorators_p`, `cp_run_deferred_member_decorators`, `cp_parser_explicit_specialization` |

Kept as they were (user): set_body over a written body and twice;
annotate on other entities; define_outside from per-specialization
decorators.

### Decisions taken here

| Point | Choice |
|---|---|
| Namespace decorators | fixed on the way: the decorators of a namespace definition were taken by the first declaration in its body (so `@dis namespace N { int x; }` discarded `x`) |
| Unique name of a discarded entity | an ABI tag (`discardedN`), so that everything mangled from it afterwards (members, vtable, typeinfo, local statics, lambdas, specializations of a discarded template, functions returning it) is distinct; symbols named before the discard are renamed (`symtab::change_decl_assembler_name`); extern "C" functions and artificial symbols get the suffix `.discarded.N` |
| Internal linkage of a discarded class | `TREE_PUBLIC` of its TYPE_DECL cleared, so that `type_visibility` makes what is declared with it afterwards internal too (members defined later, template specializations with it as argument); its members, vtables and typeinfo made internal at once |
| "Referred to" for rule 2 | odr-used (`DECL_ODR_USED`), checked at the end of the translation unit |
| Leading access-specifiers in a member's replacement | accepted (rule 8) |
| Constructors in rule 9 | all constructors count as special members (a user-declared constructor suppresses the implicit default constructor) |
| static_assert added to a complete class | allowed (declares nothing) |
| Discard of a concept, an alias | allowed (not in the list of rule 7) |
| Enumerations as decorator targets | accepted (needed by rules 4 and 7) |
| at_runtime of the replaced class's own decorators | kept |
| Injection depth default | 256 (as the replace chain and class work queue limits) |

Expectations changed in token-injection: `complete-class-add-neg.C` (the
first conversion function may be added), `remove-use-neg.C` (rewritten:
splices of discarded members work, a non-static data member cannot be
discarded), `remove-visibility.C` (members_of no longer lists a discarded
member; a static data member instead of a non-static one); in modules
`tokseq-3_a.C`, `tokseq-3_b.C`, `tokseq-5_a.H`, `tokseq-5_b.C` (rule 7: the
discarded member `gone` is a member function instead of a data member).
`decorators/adv-spec-members.C`: rules 7 and 13 for members replaced or
discarded per specialization. Rules 6b/6c: `adv-set-body-decl.C`,
`adv-forward-decl.C`, `adv-first-declaration.C`; `open-entity-frozen.C`
changed (an on_definition queued by a decorator of a declaration of `C`
may not add members: the error is at that declaration).

KNOWN_ISSUES 562, 563, 565 (560, 561, 564 resolved by the user's wording of rules 6a-6c and 9); 448 and 449 fixed, 451 changed, 520 fixed.

## Symbol names of added members

Branch `added-linkage` (user decision of 2026-12-02, milestones 续二十三;
it replaces the internal linkage of 续二十二, whose implementation,
commit d3218a07a2f, is reverted). Tests: `token-injection/added-hash-*.C`,
`modules/added-hash-*`.

### The rule

A member that metaprogramming adds to a class attached to the global
module keeps its ordinary (external) linkage, but its symbol name carries
a hash of the content of the added declaration. The same content in two
translation units is one entity (COMDAT folding, one static data member,
one static local variable, equal `&S::f`); different content gives
different symbols, which neither clash nor violate the ODR.

"Added": the member-declaration comes from injected tokens other than the
ones the class is defined in (`queue_injection` at the closing brace or
into a complete class, `add_members`, a decorator or hook, a macro
expansion in the class body); this is how `-fdump-lang-class-final` tells
added members apart. The members of a class written wholly inside injected
tokens (`define_outside`, replacement text) are ordinary written members.

Carry the tag:

- non-virtual member functions, static and non-static, operators,
  conversion functions; member function templates (and so their
  specializations);
- hidden friends defined in the added tokens (a friend function that was
  declared before the class keeps that declaration's name);
- static data members and static data member templates;
- nested classes and enumerations, so also their members, virtual tables,
  type information, and every function or variable that has them in its
  signature or (through the ordinary abi_tag inheritance) in its return or
  variable type.

Keep their names: virtual functions (also an overrider that does not say
`virtual`), constructors, destructors, copy and move assignment
operators, non-static data members, bases (all part of the class
definition, which must agree across translation units), member aliases
(no linkage), the members of an added nested class (the class carries the
tag), everything in a class in the purview of a named module (defined
once; attached to the module, an importer calls the added members), and
the members of classes without external linkage (local classes, classes
in unnamed namespaces, unnamed classes).

### The tag

An ABI tag (the `abi_tag` attribute, mangled `B <length> <tag>` after the
unqualified name, Itanium ABI; demangled `f[abi:inj...]`), so demanglers
and debuggers need nothing new:

    tag = "inj" + 16 lower-case hex digits of H        (19 characters)

`H` is the FNV-1a 64-bit hash of the bytes below. 64 bits: two different
contents of one member name of one class collide with probability about
k^2 / 2^65 for k contents (k = 10^4: 3e-12); a collision makes the two an
ODR violation as without the tag. FNV-1a is not collision-resistant
against deliberately constructed input; that is accepted (the result of a
collision is an ODR violation, not a security issue).

### Specification of the hash (for another compiler)

1. **Tokens.** The tokens of the added member-declaration as the parser
   sees them, after interpolation (`\(...)` replaced by the tokens or the
   entity or value token it produced) and after macro expansion (the C
   preprocessor's, and `name!(...)` calls replaced by their expansion),
   from its first token (an attribute, a decorator `@d`, `template`, a
   decl-specifier) up to its last, including the function body or the
   initializer written in the class. One member-declaration gives one tag
   to everything it declares (`static int a, b;`). Two exceptions at the
   end:
   - a `;` that directly follows the closing `}` of the member-declaration
     is dropped (the empty declaration after a function body, and the `;`
     after a class or enumeration body);
   - for a nested class or enumeration, the tokens end with the closing
     `}` of its body (declarators and GNU attributes after it are not
     hashed): its tag is needed before the class is complete, when its
     virtual table is named.
2. **Canonical spelling of each token.**
   - identifier, keyword: as spelled, UTF-8 (a universal-character-name
     is its character in UTF-8);
   - operator, punctuator: its primary spelling: digraphs (`<%` `%>`
     `<:` `:>` `%:`) and the alternative tokens (`and` `or` `not` `bitand`
     `bitor` `xor` `compl` `and_eq` `or_eq` `xor_eq` `not_eq`) become `{`
     `}` `[` `]` `#` `&&` `||` `!` `&` `|` `^` `~` `&=` `|=` `^=` `!=`;
   - string literal: as written, with its encoding prefix, quotes and
     escapes, raw strings with their delimiters; adjacent string literals
     are separate tokens; a user-defined string literal: the literal as
     written followed by its ud-suffix;
   - numeric literal, character literal: `#` followed by the Itanium
     `<expr-primary>` of its value as a template argument (`42` ->
     `#Li42E`, `42u` -> `#Lj42E`, `0x2a` -> `#Li42E`, `'a'` -> `#Lc97E`,
     `u8'a'` -> `#LDu97E`, `1.5f` -> `#Lf3fc00000E`, `1.5` ->
     `#Ld3ff8000000000000E`): GCC's lexer keeps the value and type of
     these literals, not their spelling (see the exceptions below); a
     user-defined numeric literal: its spelling as written including the
     ud-suffix (`12_km`); a user-defined character literal: the
     `#<expr-primary>` of the character followed by the ud-suffix;
   - entity token (an interpolated reflection `\(r)`, a splice of a
     reflection value; no spelling): `^^` followed by the Itanium
     `<reflection>` of the entity (the operand of `L Dm ... E`, as for a
     reflection template argument: `ty <type>`, `fn <encoding>`,
     `vr <name>`, `ns <prefix> <unqualified-name>`, ...); a type is
     `^^ty` and its `<type>` (`^^tyl` for `long`); substitutions start
     afresh for each token;
   - value token (from `wire_token` or the native interface; an
     interpolated constant is an entity token since 2026-12-04): `#` followed by the
     `<template-arg>` of the value (`#Li42E`; a class-type value `#tl...E`
     as for a class-type template argument).
   - floating values, literal or interpolated, are never printed in
     decimal: the Itanium `<float>` is the bit pattern of the value in the
     target's format as lower-case hex digits, most significant first
     (`float` `#Lf` + 8 digits, `double` `#Ld` + 16 digits; `long double`
     on x86-64 is the 80-bit format, `#Le` + 20 digits; `0.1` is
     `#Ld3fb999999999999aE`), so the hash depends on the exact value,
     and a target with another format gives another tag.
   `#` and `^^` followed directly by a letter are not the spelling of any
   token, so these forms cannot be confused with spelled tokens.
3. **Bytes.** The spellings joined by one space (0x20), no space before
   the first or after the last; no comments, no other whitespace. File
   names, lines, columns, the class, the order of other additions and the
   spacing of the source play no part.
4. **Hash.** FNV-1a 64: `h = 0xcbf29ce484222325`; for each byte `b`:
   `h = (h ^ b) * 0x100000001b3 mod 2^64`. The tag is `inj` followed by
   `h` as 16 lower-case hex digits, most significant first.

Test vectors (`token-injection/added-hash-vectors.C` pins them with
scan-assembler; `added-hash-node.C`, `added-hash-node-b.C`,
`added-hash-dump.C` pin three more):

1. `int f () const { return x + 1; }` (added to `struct V`)

       bytes: int f ( ) const { return x + #Li1E ; }
       hex:   69 6e 74 20 66 20 28 20 29 20 63 6f 6e 73 74 20 7b 20 72 65
              74 75 72 6e 20 78 20 2b 20 23 4c 69 31 45 20 3b 20 7d
       tag:   inj2f47f25a6c8ab8c2   (_ZNK1V1fB19inj2f47f25a6c8ab8c2Ev)

   The same tokens added to another class `W` as
   `int f () const { return x+1; };` give the same tag.

2. `static inline int counter = 0;`

       bytes: static inline int counter = #Li0E ;
       tag:   inj81b0559f14bc37b6   (_ZN1V7counterB19inj81b0559f14bc37b6E)

3. `\(t) h (bool a, bool b) const <% return a and b ? 'a' : 1.5f; %>`
   with `t` = `^^long`

       bytes: ^^tyl h ( bool a , bool b ) const { return a && b ? #Lc97E : #Lf3fc00000E ; }
       tag:   inj7d9180c260564f81   (_ZNK1V1hB19inj7d9180c260564f81Ebb)

4. (nested class, up to its closing brace)
   `struct Node { int a; virtual int get () const { return a + 1; } };`

       bytes: struct Node { int a ; virtual int get ( ) const { return a + #Li1E ; } }
       tag:   inja25f043d2220f0ae   (_ZTVN1S4NodeB19inja25f043d2220f0aeE)

5. `double k () const { return \(std::meta::reflect_constant(tenth)); }`
   with `constexpr double tenth = 0.1;` (an entity token; since 2026-12-04
   it is hashed as the splice `[: r :]` it becomes, the reflection of the
   value `vl <expr-primary>`)

       bytes: double k ( ) const { return [: ^^vlLd3fb999999999999aE :] ; }
       hex:   64 6f 75 62 6c 65 20 6b 20 28 20 29 20 63 6f 6e 73 74 20 7b
              20 72 65 74 75 72 6e 20 5b 3a 20 5e 5e 76 6c 4c 64 33 66 62
              39 39 39 39 39 39 39 39 39 39 39 39 61 45 20 3a 5d 20 3b 20
              7d
       tag:   injf6ec1b676d17fa39   (_ZNK1V1kB19injf6ec1b676d17fa39Ev)

What is not compiler-independent (GCC hashes something, but another
compiler cannot be expected to produce the same bytes; KNOWN_ISSUES 461):

- numeric and character literals are hashed by value and type, not by
  spelling: `0x2a` and `42` give the same tag (both compilers can do
  this, but it is a canonical form, not the spelling); the value of a
  multicharacter literal (`'ab'`) is implementation-defined;
- literals of GNU extensions: imaginary literals (`2i`, hashed in GCC's
  printing), `__float128` literals (`1.0q`, `1.0w`, mangled `g`/`e` as
  GCC chooses);
- GNU alternative keyword spellings (`__const__`, `__inline`,
  `__signed__`) are hashed as written; GCC-only keywords and attributes
  are tokens like any other, but only GCC accepts them;
- entity tokens whose `<reflection>` form is not settled across
  compilers: annotations (`an <index> _`: the index counts annotations in
  the translation unit, so it is not even stable between translation
  units), token sequences (`tk`, a project extension), data member
  specifications (`ds`), structured bindings (`sb`), and whatever the
  Itanium reflection proposal ends up changing in the forms
  `write_reflection` (mangle.cc) uses today;
- value tokens other than integers, floating values, class-type values
  and reflections (pointers, strings, arrays): hashed in GCC's printing;
- tokens of a parse cache marker or an element token (project internals)
  are hashed as their tokens, which another compiler would have to
  reproduce in the same form.

### Decisions (the brief left them to the implementation)

| Point | Choice |
|---|---|
| Enclosing class in the hash | no: the mangled name contains the class already; the tag depends on the declaration alone (test vector 1 in two classes) |
| Width | 64 bits (16 hex digits), prefix `inj` |
| Member templates | the tag is an attribute of the template; its specializations are copies (tsubst keeps `DECL_ATTRIBUTES`) |
| Members of class templates | a consteval block of a class template injects while each specialization is instantiated: hashed there, from the tokens injected (an interpolated `\(^^T)` gives a tag per specialization, the identifier `T` does not) |
| Added declaration that redeclares an existing member | a nested class declared in the written class and defined by added tokens: no tag (its name belongs to the class as written); a friend function definition for a function declared before the class: no tag; the out-of-class definition of a declared-only added function: the declaration's tag (declaration merging) |
| Written `[[gnu::abi_tag]]` on an added member | both tags (sorted, as the ABI wants) |
| Overrider without `virtual` | tagged when parsed, the tag removed when `finish_struct_1` finds it overrides (before anything is mangled) |
| `-Wabi-tag` | off by default (unchanged), nothing new is warned by default; with `-Wabi-tag` its existing warning names the hole below ("'Holder' does not have the "inj..." ABI tag that 'S::Node' ... has") |
| Debug information | `DW_AT_name` is the plain name (`f`, `Node`), `DW_AT_linkage_name` the tagged symbol; GDB finds members by name |
| `-fdump-lang-class-final` | `; tag inj...` after `// added by ...` for each tagged member |
| Header units | their classes are attached to the global module: tagged; the CMI keeps the attribute (`modules/added-hash-2_*`) |
| A discarded added member | internal linkage wins: its symbol carries `discardedN` only, `get_abi_tags` (mangle.cc) leaves the content tag out (`cp_added_content_tag_p`); `token-injection/added-hash-discard.C` |

### What remains an ODR violation (no diagnostic required)

- the same tokens whose names denote different entities in two
  translation units (exactly as for a handwritten inline function): the
  tag is the same, the definitions differ; also an external inline
  function that calls an added member with different content (its own
  name carries no tag; `added-hash-tu.C` shows one copy surviving);
- a declared-only added function (`int g ();` added, `int S::g () {...}`
  written) with different out-of-class definitions: the tag is computed
  from the declaration;
- a tagged nested type used as a non-static data member (or base) of
  another class whose name does not carry the tag, when the nested types
  differ (the ABI-tag hole; `-Wabi-tag` warns; KNOWN_ISSUES 460);
- differing added virtual functions, non-static data members and bases
  (they are part of the class definition).

### How it works (parser.cc, "Symbol names of added members")

- `cp_parser_member_declaration` brackets each member-declaration
  (`cp_added_frame_push` / `cp_added_frame_end`, with `-ftoken-injection`):
  the frame is active when its first token is in an injected buffer other
  than the class's (location discriminators, `cp_injected_buffer_of`) and
  the class qualifies (`cp_added_tagged_class_p`: named, external linkage,
  not attached to a named module).
- `finish_member_declaration` (semantics.cc) and
  `cp_parser_save_member_function_body` (for friends) note the
  declarations made (`cp_added_note_decl`); at the end of the frame
  `cp_added_tag_target` picks what gets a tag and `cp_added_tag_for`
  computes it from the pristine tokens (`cp_added_decl_tokens` follows
  `CPP_SPLICE_JUMP`s through expansions; injected buffers now always keep
  a pristine copy with `-ftoken-injection`); `cp_added_attach` adds it to
  the `abi_tag` attribute (`DECL_ATTRIBUTES`, or `TYPE_ATTRIBUTES` of every
  variant of a class or enumeration). A nested class or enumeration gets
  its tag at its closing brace (`cp_added_type_defined`, from
  `cp_parser_class_specifier` before `finish_struct` and from
  `cp_parser_enum_specifier`).
- `finish_struct_1` (class.cc) calls `cp_added_tags_check_virtual`.
- mangle.cc: `mangle_reflection_string`, `mangle_template_arg_string`
  (the spellings of entity and value tokens); everything else is the
  existing ABI-tag mangling.

KNOWN_ISSUES 460-466.

## Standard conformance fixes 2026-12-03

User decision of 2026-12-03 ("那个gcc能不能改成和标准一致"): three places
where GCC (upstream behaviour, not this project's) differed from the
standard, listed in the Clang port's `recon/clang/gcc-divergences.md`.
Tests: `reflect/tparm_object1.C`, `reflect/default_init1.C`,
`reflect/using_enum1.C`; `reflect/expr7.C`, `reflect_constant_string1.C`,
`reflect_constant_array1.C` and `constant_of7.C` (`constant_of` of an
array variable is `reflect_constant_array` of it) changed their
expectations.

### 1. A template parameter object is an object, not a variable

`reflect_constant_string`, `reflect_constant_array` (and so what
`define_static_string`, `define_static_array` and `define_static_object`
point into) return a reflection of a template parameter object
([meta.reflection.array]); `is_object` must be true and `is_variable`
false. GCC made those reflections with `REFLECT_UNDEF`, which classifies a
`VAR_DECL` as a variable, while `reflect_constant` of a class value and
`template_arguments_of` already used `REFLECT_OBJECT` for the same kind of
handle.

The one place: `get_reflection_raw` (reflect.cc), which builds every
reflection made in reflect.cc, turns `REFLECT_UNDEF` into
`REFLECT_OBJECT` when the handle is a `DECL_NTTP_OBJECT_P` variable. The
predicates and queries read the kind, so they follow without change:
`has_parent` and `has_identifier` are now false, a splice yields the
object (the `VIEW_CONVERT_EXPR` wrapper of object reflections), and the
reflection mangles as an object (`Dm ob L_Z <name> E`) instead of a
variable (`Dm vr <name>`), so a template argument
`reflect_constant_string("hi")` changes the symbol name of the
specialization. `display_string_of` (`"hi"`), `type_of`, `extract`,
`size_of` and `constant_of` give what they gave before.
`members_of` never listed these objects (they have no context). `^^c` for a
class-type template parameter `c` stays ill-formed ([expr.reflect]).

### 2. Default-initialization of `std::meta::info`

[dcl.init.general]: default-initializing an object of type
`std::meta::info` zero-initializes it (the null reflection); arrays are
default-initialized element by element, classes by their default
constructor, which default-initializes the members. GCC did this only for
a variable of type `info` itself (`info l;`); `info a[3];`, `new info`,
`new info[n]`, `new T` with `T = info`, and `info` members of classes
were left uninitialized.

The rule is one function, `build_default_init (type)` (init.cc): the
initializer that default-initialization gives when no non-trivial
constructor does the work, or `NULL_TREE`: the null reflection for `info`,
and for an array of constant bound or a non-union class with a trivial
default constructor a `CONSTRUCTOR` of its `info` subobjects
(`CONSTRUCTOR_NO_CLEARING` when other subobjects stay uninitialized, so
reading them is still not a constant expression). Its callers are the
places that default-initialize without a non-trivial constructor:

- `check_initializer` (decl.cc), variables: as `DECL_INITIAL`, as before
  for the scalar case, so that the constant evaluator sees it for an
  automatic variable; constant (usable in constant expressions when const)
  only when nothing stays uninitialized;
- `build_new_1` (single object) and `build_vec_init` (each element of an
  array new or of an array member);
- `perform_member_init`: a member without a mem-initializer or default
  member initializer, in a user-provided or non-trivial implicit
  constructor;
- `build_over_call`: the call of a trivial default constructor, which GCC
  elides (`S s;` with `S() = default;`, arrays of such classes, members of
  such class type).

`const info c;`, `const info a[2];` and `new const info` are accepted (a
const object may be default-initialized when its type is `info` or an
array of it, `check_for_uninitialized_const_var`, `build_new_1`,
`perform_member_init`); a class with an `info` member and no default member
initializer is still not const-default-constructible. Without
`-freflection` `build_default_init` returns at once.

### 3. `^^S::R` for an enumerator brought in by `using enum`

[enum.udecl] makes a using-enum-declaration equivalent to a
using-declaration for each enumerator, and [expr.reflect] makes a
reflect-expression ill-formed when lookup finds a declaration that
replaced a using-declarator. In a class GCC represents each such
using-declarator by a clone of the enumerator (`CONST_DECL_USING_P`,
class.cc `handle_using_decl`), which `^^S::R` reflected as an entity of
its own (`^^S::R != ^^Color::R`). `get_reflection` now rejects
`CONST_DECL_USING_P` with the existing "cannot be applied to a
using-declaration" error, which also covers `struct U { using Color::B; };`
and class templates; at namespace and block scope GCC already rejected it.
GCC's own test `expr7.C` had a TODO for this; it now expects the errors.

## ABI v22: references to template parameter objects 2026-12-03

User decision of 2026-12-03 ("我认为可以把这个abi的问题改掉，可以先记录下来这个问题，暂时不报给gcc。"):
fix the mangling, gated on a new ABI version as upstream does, and do not
report it upstream for now. Record of the upstream bug:
`recon/gcc-notes/upstream-tpo-reference-mangling.md` in the project repo.

The name of a C++20 template parameter object is already its mangled name,
`_ZTA <template-arg>` (`mangle_template_parm_object`, a `<special-name>`).
Where another mangled name refers to the object, as a template argument
of reference type (`k<c>` for `template<const C& r> int k()`), inside an
expression (`q<c.i>`) or as a reflection (`Dm ob`), GCC wrote it as
`L _Z <encoding> E`, and the encoding of a global variable is its
`<source-name>`: `L_Z15_ZTAXtl1CLi4EEEE`. Itanium's `L <mangled-name> E`
gives `L_ZTAXtl1CLi4EEEE`, which Clang emits; one object had two
manglings in GCC. Upstream behaviour since C++20 class NTTPs (g++ 13.3
through trunk 8c4c17aabe4).

- `latest_abi_version` (c-opts.cc) is 22, the default; invoke.texi
  documents version 22 ("first appeared in G++ 17"; upstream may assign 22
  to something else first, then this number moves when we merge).
  `g++.dg/abi/macro0.C` expects `__GXX_ABI_VERSION` 1022.
- The one fix point is `write_mangled_name (decl, top_level = false)`
  (mangle.cc): for `VAR_P && DECL_NTTP_OBJECT_P` and `abi_check (22)` it
  writes `IDENTIFIER_POINTER (DECL_NAME (decl))`. `write_expression`
  already reached it for decls (so subobjects and `Dm ob` follow);
  `write_template_arg`'s `DECL_P` branch, which wrote `_Z` and
  `write_encoding` itself, now sends template parameter objects there too.
  Other decls keep `write_encoding` there: routing all of them through
  `write_mangled_name` would add the ABI tags of a variable
  (`B<tagged>` with `[[gnu::abi_tag("x")]]` from `L_Z6taggedE` to
  `L_Z6taggedB1xE`, Clang's form) at every ABI version, an unrelated
  change; checked with a before/after symbol diff of 19 decl arguments
  at `-fabi-version=0/2/21` and the default.
- `abi_check` sets `need_abi_warning`, so `-Wabi=21` reports each changed
  name, and with the default `-fabi-compat-version` (18) a definition also
  gets the old name as an alias (`.set _Z1kIL_Z15_ZTA...,_Z1kIL_ZTA...`):
  objects built by older GCC that refer to it still link. Under
  `-fabi-version=21` the old names are the definitions.

Tests: `reflect/tparm_object_mangle1.C` (C++20: reference argument,
subobject, `auto` parameter; names that use only the value unchanged),
`tparm_object_mangle2.C` (`Dm ob` of `reflect_constant` of a class value,
`reflect_constant_string`, a subobject), `tparm_object_mangle3.C`
(`-fabi-version=21 -fabi-compat-version=21`: old names, no new ones),
`tparm_object_mangle4.C` (`-Wabi=21` warnings); `reflect/mangle1.C`
(case 122) expects `L_ZTA`. The default symbols match the Clang port's
except two separate differences, not changed here: the cv-qualification of
array elements in the object's value (`A3_Kc` vs `A3_c`, the divergence
recorded next to this one), and a subobject reference (GCC `dt L_ZTA...E
1i`, Clang `so Ki L_ZTA...E E`). Both the subobject form and the
substitutions inside the object's name were changed later, still under
v22: see "Reflection defect fixes (refl-fixes)", item 12.

## Hiding declarations and block expressions 2026-12-03

User decision of 2026-12-03, paper §"Blocks as expressions"
(`paper/token-injection.tex`): two core-language additions for macros,
both enabled by `-ftoken-injection` (no flag of their own).

### 1. The hiding marker `new`

`new` written immediately before a declarator-id (after the
decl-specifiers and any ptr-operators: `auto new v = f (v);`,
`int *new p = p + 1;`, `int &new r = r;`; in a structured binding before
each name, after a pack's `...`: `auto [new a, b] = ...`) marks that
declarator only. A marked variable may redeclare any visible variable of
the same name in the function body: a parameter, an init-statement or
condition name, a variable of the same or an enclosing block. In its
initializer the name denotes the earlier variable; if none is visible it
denotes the variable being declared, as today. `new` with nothing to hide
is accepted and has no effect. Unmarked declarations are unchanged.

Fix points:

- Parsing: `cp_parser_hiding_marker_p` (parser.cc) is the one test,
  `new` followed by an identifier, under `-ftoken-injection`.
  `cp_parser_direct_declarator` consumes it just before the
  declarator-id and sets `cp_declarator::hiding_p` on the `cdk_id`;
  `cp_parser_decomposition_declaration` records it per name. Whether a
  statement is a declaration is decided before the declarator is reached
  (by the first name being a type), so `t * new P;` with a variable `t`
  stays an expression and a statement beginning with `new` stays a
  new-expression; no new tentative parse was added.
- Marking: `start_decl` (decl.cc) turns the declarator flag into
  `DECL_HIDING_P` (`lang_decl_base::hiding_decl_p`, streamed by
  module.cc) on a non-extern variable at function scope, before
  `pushdecl`; anything else declared through `start_decl` (namespace or
  block-scope function, typedef, extern, namespace-scope variable) gets
  "`new` can only mark a variable declared in a block scope of a function
  body". `grokdeclarator` gives the same error for every other context
  (parameters, members, handlers, template parameters). Template
  instantiation copies the flag with the decl (`tsubst_decl`).
- Binding: `pushdecl` (name-lookup.cc). For a `DECL_HIDING_P` variable
  whose scope already binds a variable of that name, it skips
  `duplicate_decls` and pushes a second `cxx_binding` for the same scope
  above the first, so both variables are in the scope's names (and the
  BLOCK): two objects, destroyed in reverse order by their own cleanups.
  `pop_local_binding` finds a binding below the innermost one of the same
  scope (poplevel pops in forward order when asked to reverse).
  `check_local_shadow` returns at once for a hiding declaration: no
  [basic.scope.block]/[basic.scope.param]/handler errors and no
  `-Wshadow` (the marker says the hiding is meant; unmarked declarations
  warn as before).
- Initializer: if lookup of the name finds a block-scope variable or
  parameter (of this function or, from a lambda, of an enclosing one,
  capture proxies included) when the marked variable is pushed, the
  variable goes on `hiding_init_pending`; `lookup_name` skips its binding
  while it is there, so the initializer (including lambda captures and
  implicit captures in it) finds the earlier variable. `cp_finish_decl`
  takes it off (for a structured binding, every name; range-for reaches
  `cp_finish_decl` after the range), and so does `pop_local_binding`.
  Names in templates are bound when the template is parsed, so
  instantiation needs nothing more.
- Binding order: an implicit capture made in such an initializer
  (`auto new outer = outer + k;` in a lambda, capturing the enclosing
  `outer`) pushes the capture proxy into the outermost block of the
  lambda body while the pending inner binding of the same name already
  exists. `create_local_binding` put every new binding on top of the
  identifier's stack, which was harmless only because a proxy for X was
  never made while an inner binding of X existed; it now inserts a
  binding for an enclosing scope below the bindings of the scopes nested
  in it (`do_pushdecl_with_scope` records the real current scope in
  `pushdecl_inner_level`). Without that, popping the inner block hit the
  assertion in `pop_local_binding`.

Decisions where the rule was open: the earlier variable is whatever
block-scope variable or parameter unqualified lookup finds, which includes
an enclosing function's variable seen from a lambda body and a lambda's
captures; static locals may be marked; handler parameters and
init-captures cannot be marked (the latter are not declarators); marked
declarations do not get `-Wshadow`.

### 2. Block expressions

GNU statement expressions already are the paper's block expressions in
almost everything: block scope, value of the last expression statement
with array/function decay and `void` otherwise, locals destroyed when the
block ends after the value is initialized, jumps out allowed (they run
the cleanups of the enclosing full-expression's temporaries, which are
`TRY_FINALLY` after gimplification), jumps in diagnosed ("enters
statement expression"), constant evaluation including `return`,
`break` and `continue` out of the block inside a constexpr function. Under
`-ftoken-injection` four differences are removed:

- constant evaluation of a block expression that declares a variable
  outside a constexpr function (`static_assert (({ int n = 3; n * 2; })
  == 6);`, a template argument, a `constexpr` variable's initializer):
  `potential_constant_expression_1` rejected reading `n` because its
  function is not constexpr, although its lifetime begins within the
  evaluation. Variables whose `DECL_EXPR` the check walks are recorded in
  `pce_local_vars` (constexpr.cc) and reading them is accepted; the
  evaluator itself already handled them;

- no `-Wpedantic` "ISO C++ forbids braced-groups within expressions"
  (cp_parser_primary_expression);
- allowed in a template-argument list inside a function body
  (`I<({ int n = 3; n * 2; })>`, `is_same_v<decltype (({ a; })), int>`);
  outside function bodies still an error;
- the value is always a prvalue: a block of one expression statement
  naming an lvalue (`({ a; })`) was an lvalue in GNU C++, because
  `pop_stmt_list` returns a one-statement list as that statement, so
  `({ a; }) = 5` assigned to `a` and `decltype (({ a; }))` was `int&`.
  `finish_stmt_expr` (semantics.cc) wraps a glvalue result in `rvalue`.

Tests: `token-injection/shadow-new-basic.C`, `shadow-new-cond.C`,
`shadow-new-template.C`, `shadow-new-parse.C`, `shadow-new-neg.C`,
`shadow-new-wshadow.C`, `stmtexpr-value.C`, `stmtexpr-jump.C`,
`stmtexpr-neg.C`.

## Operator macro declarations; the annotation removed 2026-12-04

User decision of 2026-12-04 (`recon/milestones-r1.md`, last entry of Part
40): operator macros are declared like named expression macros (R6),
without `!`, and the annotation form is removed.

### 1. Rule

    template-head(opt) friend(opt) consteval name ! ( parameter-list ) = impl ;
    template-head(opt) friend(opt) consteval operator-function-id ( parameter-list ) = impl ;

e.g. `consteval operator or(Bool, Bool) = or_impl;`,
`consteval operator[](this const Tup& t, std::size_t i) = at_impl;`,
`consteval operator!(V) = not_impl;`, `consteval operator,(V, V) = c;`,
`consteval operator()(F, int) = call_impl;`.

- Semantics of operator macros unchanged: the parameter list is used for
  overload resolution only, no return type, `impl` is a consteval
  function `(std::meta::token_sequence receiver, std::meta::token_sequence
  args)`, the left (or only) operand is the receiver and the right operand
  the args, selection in templates, folds and deferred regions as before.
  `operator=`, `operator[]` and `operator()` may be non-members.
- At class scope the declaration is a friend whether or not `friend` is
  written; in a block it is an error (as R6).
- `^^operator or` is the reflection of `impl`; a name with more than one
  macro declaration (or a macro declaration and other functions) is
  ambiguous, as R6.
- `= identifier` distinguishes the declaration from `= default` and
  `= delete`: `consteval operator@(...)` without `= impl`, or with
  `= default` / `= delete`, is parsed as an ordinary (ill-formed: no
  type) declaration.
- The implementation is checked at the declaration, for named and
  operator macros alike (it was checked only when a call selected the
  declaration): it must designate a single consteval function callable
  as a raw-token macro (`cp_raw_macro_fn_p`). A dependent implementation
  (`= impl<T>`) is checked when the declaration is instantiated.
- `[[=std::meta::macro_expr(^^impl)]] ... = default;` is gone, with
  `std::meta::macro_expr` in `<meta>`. An annotation of a user class
  named `macro_expr` is an ordinary annotation and makes no macro.

### 2. Implementation: one declaration path

- `parser.cc` `cp_parser_macro_declaration` (was
  `cp_parser_macro_declaration_rewrite`), called at the start of
  `cp_parser_decl_specifier_seq`: recognizes
  `friend(opt) consteval` followed by `name !` or an operator-function-id
  (`cp_macro_operator_id_length`: `operator` and one punctuator, `()`,
  `[]`, `co_await`; not conversion functions, literal operators,
  `new`/`delete`) and `(`; scans the parameter list with peeks (an
  operator-function-id declaration is one only if `= x` follows with `x`
  not `default`/`delete`/`;`); replaces the declaration in the token
  stream by `^^ impl friend(opt) decltype(auto) name ( params ) =
  default` (leading `this` dropped; the `;` stays), parses `^^ impl`
  with `cp_parser_reflect_expression` (it must end exactly where the
  declaration tokens start) and returns the attribute, which the caller
  appends to `decl_specs->attributes`. The `^^ impl` is followed by a
  `;` token so that a type-id operand stops there. After an error (a
  missing `= impl`, which skips to the `;` or past a `{...}` body; an
  empty or malformed implementation) the macro is still declared, with
  `error_mark_node` as implementation, so its uses give no more errors.
- The rewrite is spliced without a macro name and its buffer is marked
  `injected_buffer::rewrite` (`parser.h`); `next_token_injection_site`
  skips such buffers, so diagnostics of the declaration get no "in
  expansion of macro" / "in token sequence injected here" lines (R6 had
  them).
- Representation (`tree.cc`): the internal attribute `macro ` (scoped
  `internal `, like `annotation `; the name has a space and cannot be
  written in source) with arguments `(^^impl, FORM)`:
  `build_macro_attribute`, `lookup_macro_attribute`, and the accessors
  `macro_expr_info (fn)` (was `macro_expr_annotation`),
  `macro_expr_impl`, `macro_expr_form` (`enum macro_form` in
  `cp-tree.h`). `handle_macro_attribute` checks the implementation
  (`cp_macro_impl_fn`, `parser.cc`) once it is not dependent; a bad one
  is replaced by `error_mark_node` (`macro_expr_impl` then returns
  `error_mark_node`). In templates a dependent `^^impl<T>` makes the
  attribute late (ordinary `is_late_template_attribute`) and
  `tsubst_attribute` substitutes it with the declaration; modules stream
  it with the other `DECL_ATTRIBUTES`.
- Removed: the macro branch of `handle_annotation_attribute` (return type,
  member, lexical-lookup checks of a user-written annotation), the
  `macro_expr default` marker (`macro_expr_set_defaulted`,
  `macro_expr_defaulted_p`) and its "must be declared `= default`" and
  "cannot have a body" errors, the `macro_expr` constructor-value
  decoding, `struct macro_expr` in `<meta>`. `-fmacro-lookup=lexical`
  is diagnosed once, in `cp_parser_macro_declaration`.
- Unchanged consumers, now keyed on the attribute: `decl.cc`
  (`= default` makes no body; `cp_declaring_macro_expr_p` lets `=`, `[]`,
  `()` be non-members in `grok_op_properties`; "is an expression macro"
  in `require_deduced_type`), `decl2.cc` `grokfield`, `call.cc`
  (`macro_expr_op_slot`), all selection code in `parser.cc` and `pt.cc`.
  `cp_splice_macro_fn` still maps a reflection of a macro declaration to
  its implementation.

### 3. Decisions where the rule was silent

- `this` on the first parameter of an operator macro is allowed and
  changes nothing (`MACRO_FORM_OPERATOR` either way): the left or only
  operand is always the receiver, and an operator has one call form.
- The implementation check at the declaration applies to named macros
  too (one path); `macro-expr-neg-declaration.C` expected these errors
  at the call before.
- Operator macros get their own form value (3) so that the name-call
  filters (`cp_macro_filter_form`) never consider them.
- At class scope `impl` must be declared before the macro declaration
  (it is parsed where the declaration is, as the annotation was).
- Tests whose named macros were called in both forms through the
  annotation now use the receiver form (`this`), except the Logger exit
  example, which keeps both styles by declaring the free form under a
  second name (`log_to!`), since one parameter list cannot have both
  forms (KNOWN_ISSUES 510).

### 4. Tests

All tests that used the annotation were migrated (one parameter list per
declaration, test intent kept); `macro-expr-neg-declaration.C` and
`friend-macro-neg.C` rewritten for the new declaration errors (the
return-type, member and two-annotation cases have no counterpart in the
new syntax); `macro-expr-neg-flag-off.C` (without -fproc-macro the
declarations are ordinary syntax errors); new `macro-expr-annotation-neg.C`
(the annotation is an ordinary annotation), `macro-expr-operator-decl.C`
(operator spellings, `this`, class scope, templates, `^^operator@`).
48 files changed (token-injection, modules `tokseq-1`/`-2`/`-5`,
decorators `integration-friend-macros.C`), 2 new.

## Interpolation takes no plain values; interpolated reflections parse as a splice 2026-12-04

Spec: `recon/milestones-r1.md` Part 40, "Interpolation takes no plain
values" and "Interpolated reflections parse strictly as a splice".

### 1. Rule

- `\( e )` (and `$e`, `${e}`, the pack forms, the separator of
  `\(e...; sep)`) takes a token sequence (inserted), one token (`token`,
  `operators`, `punctuator`) or a reflection (`info`, or a class implicitly
  convertible to it). Anything else is an error:
  "'\( )' takes a token sequence, a token or a reflection, not a value of
  type 'T'", with the note "a value is inserted as
  '\(std::meta::reflect_constant(v))'". Strings: `\(std::meta::str_lit(s))`.
- An interpolated reflection `r` parses exactly as `[: r :]` written at that
  place, with `typename` / `template` implied by what `r` is. So
  `[: \(r) :]` is `[: [: r :] :]` and `^^\(r)` is `^^[: r :]` (valid for a
  type, `^^typename [: r :]`; for a variable "'^^' cannot be applied").
  A reflection of the class being defined is not its injected-class-name
  any more, and a class-key or `enum` written before a type token is not
  dropped (`struct \(T) x;` is an error, as `struct [: r :] x;` is). It is
  never a declarator-id; no access checking (as for splices); constructors
  and destructors follow `-fsplice-ctor-dtor`. A constructor is declared by
  name: `\(std::meta::id(identifier_of(^^S)))(int)`.
- Kept: `typename \(T)` not followed by `::` is the implied `typename` (the
  written one is dropped, the type token already means the type).

### 2. Implementation: one place decides

- `<meta>`: the concept `std::meta::__interpolable<T>` is the rule
  (convertible to `token_sequence` or `info`, or `token` / `operators` /
  `punctuator`, or a class with an `info` conversion so that an ambiguous
  conversion is the usual ambiguity error). `__interp` dispatches on it and
  has a `static_assert` with the same message as a backstop; the value
  branches (kind 0 value token, kind 14 wire) are gone.
- parser.cc: `cp_finish_interpolator_operand (e, loc, complain)` checks an
  operand against the concept (`build_concept_check` +
  `evaluate_concept_check`, the type an lvalue reference for an lvalue) and
  replaces a constexpr local of an enclosing function by its value (the old
  `token_interpolator_constant_operand`). Every interpolator call is built by
  `build_interpolator_call`, which finishes each argument: `\(e)`, the pack
  forms, the separator, `$name`, `${e}`, `\id`. `cp_interpolator_fn_p (fn)`
  recognises the three `std::meta::__interp*` functions.
- pt.cc, `tsubst_expr` CALL_EXPR: after the arguments are substituted, an
  interpolator call finishes its arguments the same way. That gives the
  check at instantiation, and fixes defect 13: in a template the operand is
  replaced by the value of a local constexpr `token_sequence` / `token` /
  `info` at instantiation instead of being an uncaptured local.
- `cp_materialize_injection` is the one place where entity tokens get their
  meaning. Removed: the `[: \(r) :]` and `^^ \(r)` special cases, the
  injected-class-name, the class-key / enum dropping, and the
  `class_scope_p` parameter (all ~22 callers).
- The reflection token that materialization puts between `[:` and `:]`
  is marked (`cp_token::splice_operand_p`): it is the operand of a splice,
  not an entity token, so when the same tokens are injected again (an
  entity token put into a nested literal by `\^(r)`, injected once with
  the outer tokens and again with the inner literal's) the splice stays
  `[: r :]`. The removed `[: \(r) :]` special case used to hide this
  (`entity-token-nested-reinject.C`, `decorators/diag-reserved-names.C`).
- A constant reflection interpolated (`\(reflect_constant(42))`) is an
  entity token; it parses as `[: r :]`, i.e. the constant.
  `display_string_of` and `__report_tokens` print it as
  `std::meta::reflect_constant(42)`, `pretty_string_of` adds `/*entity*/`.
  The native interface's `token_value` reads an entity token whose
  reflection is an integer or floating constant as that scalar.
- Value tokens remain only from `std::meta::wire_token(v)` (new, for a wire
  type: what `\(v)` of a wire value used to do) and from the native
  interface (`append_value`).

### 3. Display fixes

- Character constants print with their encoding prefix and an escaped
  character: `u8'b'`, `u'c'`, `U'd'`, `L'c'` (they printed as 98 / 99).
- Extended floating literals print as a literal with suffix
  (`1.5e+0f16`, `1.5e+0bf16`, `df`/`dd`/`dl`, `fN`/`fNx`), the digits
  canonical with max_digits10 of the type, not as a cast.
- A numeric user-defined literal keeps its spelling and suffix (`1.5_x`).
  All in `print_token` / `print_literal_token_value`.

### 4. Decisions where the spec was silent

- Strings are inserted with `str_lit`, values with `reflect_constant`; a
  `std::source_location` value is not a structural type, so the tests pass
  its file and line instead.
- A splice as a template argument needs parentheses in C++26:
  `get<(\(reflect_constant(i)))>()`; the tests were changed accordingly.
- `wire_token` was added rather than letting `reflect_constant` of a wire
  value make a value token: the wire encoding stays explicit.
- Constant reflections print as the call that makes them, so the text
  parses again.

### 5. Tests

`interp-value-bad-type.C` (the errors, in templates too, `$k`, `${k+1}`,
packs), `interp-value.C`, `interp-info-other.C`, `splice-interpolated-constant.C`
(`[: \(^^C1) :]`, `[: \(^^rk) :]`), `inject-entity-more.C`,
`inject-value-roundtrip.C`, `token-bound-elements.C`, `wire-compile-time.C`,
`printing.C`. Every test and library file using a plain-value interpolation
was migrated (about 90 token-injection tests, modules `tokseq-*`,
token-reflections, `contrib/token-injection`).

## Reflection defect fixes (refl-fixes)

Divergences from Clang listed in `recon/clang/gcc-divergences.md` where
Clang is right. The numbers are that list's.

1. **Alias template specialization mangling**: already fixed by
   fd9207af59ae (`reflect/mangle-alias-template-args.C`); nothing changed.
2. **`obj.[:base:]` with `obj` of a class derived from the base-specifier's
   class** (typeck.cc, `finish_class_member_access_expr`): the binfo
   designates the B subobject of a D, D being `direct_base_derived`. If the
   object's class is not D, `lookup_base (object, D, ba_unique)` finds the
   D subobject first (ambiguous: error; not a base: `error_not_base_type`),
   then the binfo path applies. Access is not checked, as for the
   base-specifier itself (the splice already names a specific subobject).
3. **Value-dependent annotations on base-specifiers** (pt.cc,
   `tsubst_base_annotations`): annotations of a base-specifier are
   substituted for every instantiation into fresh nodes; for a pack
   expansion base, annotations that use the pack are expanded with it and
   each expanded base gets its own list (mismatched lengths are an error).
   decl.cc `xref_basetypes` no longer runs the annotation handler on a
   type-dependent value in the pattern. Previously they were copied
   unsubstituted (dropped) and the pack form crashed.
4. **`has_linkage(^^::)`** (reflect.cc, `reflection_linkage_decl`): one
   helper decides what the four `has_*linkage` queries look at, and gives
   no entity for the global namespace (it has no name, so no linkage
   [basic.link]/2), for kinds that cannot have linkage, and for types
   without a linkage name. `has_linkage1.C` and `has_external_linkage1.C`
   expected the old answer and were changed.
5. **`return_type_of` dealiases**, like `type_of`: a typedef-name does not
   introduce a new type ([dcl.typedef]); a reflection of an alias arises
   only from naming the alias (or from `members_of`), not from asking for a
   property of a function type; the std::meta wording for
   `template_arguments_of` says the result is "never a type alias"; and the
   `dealias` example shows a function returning the underlying type.
   `strip_typedefs (TREE_TYPE (r))`.
6. **`void S::fn([:^^int:])`** (parser.cc, `cp_parser_simple_declaration`):
   a parameter-declaration of a declarator whose declarator-id is
   qualified and names a function is a type-only context
   ([temp.res.general]/4.4.3, P0634). Template declarations already passed
   `CP_PARSER_FLAGS_TYPENAME_OPTIONAL` to `cp_parser_init_declarator`;
   simple declarations now do too, and `cp_parser_direct_declarator`
   already drops it for unqualified names and for names that lookup does
   not find as functions.
7. **Annotation identity** (reflect.cc, `compare_reflections`): the
   annotation is the attribute's TREE_LIST node, but storing a reflection
   in a constexpr variable goes through `unshare_expr`
   (`cxx_eval_outermost_constant_expr`), whose `copy_tree_r` copies the
   TREE_LIST and keeps its TREE_PURPOSE; generic `walk_tree` does not walk
   TREE_PURPOSE. Equality is now identity of the purpose node (or of the
   argument list). For that to distinguish annotations, every annotation
   gets its own purpose node: `attribute_purpose_copy` in
   `tsubst_attribute` and in base annotations, so instantiations and the
   elements of an expanded `[[=N...]]` compare unequal.
   `cp_walk_subtrees` no longer walks into an annotation REFLECT_EXPR.
8. **`(void)t1<int>()` for an escalated template returning a reflection**
   and 9. **`mk().i` on a consteval-only class**: the value of an immediate
   invocation outside an immediate context must not be consteval-only
   ([expr.const.const]/3). `cp_fold_immediate_r` (cp-gimplify.cc) checks
   the evaluated value where the call is replaced, with the call's
   location; this covers calls to functions promoted to consteval only at
   end of TU (`at_eof > 1`, the caller already genericized) and member
   reads from a class result, after which only the value's constituents
   (located in the consteval function) remain. `check_out_of_consteval_use_r`
   (reflect.cc) also evaluates an immediate invocation of class type whose
   value is consteval-only, so a variable initializer (`int k = mk().i;`,
   folded to `1` before genericization) is diagnosed; in an
   immediate-escalating function it escalates instead.
10. **Namespace alias to `[:R:]` in a template** and 11. **reflection of a
    dependent namespace alias**: `do_namespace_alias` adds a DECL_EXPR for
    a block-scope alias to a splice, and `tsubst_namespace_alias` (pt.cc)
    instantiates it once per instantiation as a local specialization: a
    new NAMESPACE_DECL alias of the substituted namespace, or the
    `check_namespace_splice` diagnostic (non-namespace, global namespace).
    `^^A` and uses of `A` in the instantiation find that alias.
12. **Subobject template-parameter-object references** (mangle.cc, ABI v22,
    the pattern of 8bd752743db: `-fabi-version=21` keeps the old names,
    `-Wabi=21` warns, the default compat version emits the old names as
    aliases). `write_subobject_reference` writes Itanium's
    `so <referent type> <expr> [<offset>] <union-selector>* [p] E`
    (cxx-abi #47) for a template argument that refers to a subobject: a
    reference argument, a pointer argument (`ad so ... E`), and a pointer
    or reference member of a class-type argument's value. The base is any
    variable (globals too, as Clang and Itanium do) or template parameter
    object; the offset is the byte offset from COMPONENT_REF and ARRAY_REF
    paths; union selectors are written outer to inner as `_` or
    `_<index-1>` of the active member. Also under v22, a template parameter
    object inside another name is written as `_ZTAX <expr> E` with the
    enclosing name's substitutions (`S1_`), not by copying its DECL_NAME,
    which restarted the substitutions (Clang shares them). Symbols for the
    cases in `abi/nttp-subobject1.C` equal Clang's.
19. **Statement-expression class prvalue destroyed twice in constant
    evaluation** (semantics.cc, `finish_stmt_expr_expr`): the result
    TARGET_EXPR is marked eliding and becomes the outer object; its cleanup
    is now dropped, the outer TARGET_EXPR owns destruction. Pre-existing
    upstream behaviour (system g++ 13.3 gives the same wrong value for
    `({ D d{&n}; R{n+1,&n}; }).x` and for `R r = ({ R{1,&n}; })`), not
    introduced by 3a44609a489.

Tests: `reflect/splice-base-derived.C`, `splice-base-derived-neg.C`,
`annotations-base-dependent.C`, `return_type_of_alias.C`,
`splice-param-qualified.C`, `annotation-identity.C`,
`consteval-only-escalated.C`, `consteval-only-member-read.C`,
`namespace-alias-dependent.C`, `namespace-alias-dependent-neg.C`;
`abi/nttp-subobject1.C` (v22), `nttp-subobject2.C` (v21),
`nttp-subobject3.C` (`-Wabi=21`); `ext/stmtexpr-constexpr-dtor.C`.

## `__builtin_meta_hash`

`consteval size_t __builtin_meta_hash (std::meta::info r)` (declared under
`-freflection`, so `__has_builtin` is true there; an immediate function like
the other reflection builtins). Spec shared with the Clang port:

- FNV-1a 64 (offset basis 0xcbf29ce484222325, prime 0x100000001b3) over the
  bytes of the Itanium mangling of `r` as a template argument from `Dm` up to
  and including the reflection's closing `E` (the `L` of the
  `<expr-primary>` is not hashed), produced by a fresh mangling (no
  substitutions from a surrounding name): `mangle_template_arg_string`.
- The null reflection hashes to 0.
- Kinds without a stable mangling hash `Dm` + kind tag + `E`: token
  sequences `DmtsE` (GCC's `tk` mangling is a project extension) and
  annotations `DmanE` (their index depends on mangling order). All other
  kinds have a mangling.
- Deterministic (no addresses); equal reflections have equal manglings.
  An alias and its target are different reflections and hash differently.

Implementation: `cxx_eval_meta_hash` (constexpr.cc), `CP_BUILT_IN_META_HASH`.
The support library's `ti::hash_code(std::meta::info)` already calls it when
`__has_builtin (__builtin_meta_hash)`. Values checked equal to Clang's:
`^^int` DmtyiE 0x6602e6ff9fab351f, `^^ns` Dmns2nsE 0xea3cdb885dc94b51,
`^^ns::S::mem` Dmdm2ns1S3memE 0xacd69cd6b9aa52bf, `^^ns::fn` (`void(int)`)
DmfnN2ns2fnEiE 0x24461edafe04ad76, `reflect_constant(42)` DmvlLi42EE
0x9b814aa047681eb3, null 0, DmtsE 0x41a84a1e9a08c19a, DmanE
0xb1661b1ed9141bc8. Test: `reflect/meta_hash1.C`.

## Native C++ layer renamed `tin` -> `gtl::native`

User decision: the support library's namespace is `gtl` ("generative template
library"), and the native macro C++ layer moves under it: `tin::...` is now
`gtl::native::...` (`tin::typed` -> `gtl::native::typed`, `tin::wire` ->
`gtl::native::wire`, also in its compile-time branch, and the `::tin::wire::check`
string the wire macro emits). Renamed in `contrib/token-injection`
(`token_injection_native.hpp`, `token_injection_wire.hpp`, `example/`) and
`g++.dg/token-injection/wire-compile-time.C`. The C ABI is unchanged:
`tin_api`, `TIN_EXPORT`, `TIN_API_VERSION`, `TIN_WIRE_CONSTEXPR` and the C
structs of `token_injection_native.h`. Earlier sections of these notes keep
the old spelling `tin::`.

## `__builtin_meta_is_open` removed 2026-12-04

`cp_meta_is_open` (reflect.cc), its declaration, `CP_BUILT_IN_META_IS_OPEN`
and the builtin `__builtin_meta_is_open` were dead: nothing in `<meta>`,
the headers or the testsuite called it; `std::meta::is_open` goes
through `cp_entity_open_p` (parser.cc). `cxx_eval_meta_remove` lost its
`is_open_p` parameter.

## Constexpr variables holding a pointer to an immediate function (P4101R1) 2026-12-04

`constexpr auto b = plus1;` (plus1 consteval), `constexpr auto pm = &O::f;`,
`constexpr H h{plus1};` are accepted: the value is a consteval-only value,
like a reflection. Removed the xfails in reflect/value1.C:25, value2.C:14
(that marker had been commented out), init4.C:52; new test
reflect/consteval-only-fnptr1.C.

- `cxx_eval_outermost_constant_expr` no longer rejects a result naming an
  immediate function (with -freflection) when it initializes a constexpr
  variable (`object`), or when it is a non-manifestly-constant fold that is
  not an immediate invocation (`cp_fold`'s `maybe_constant_value`). This is
  how folding a `std::meta::info` variable produces a REFLECT_EXPR. The fold
  output is checked in genericize. Manifestly constant contexts without an
  object (template arguments, non-constexpr static initializers) and
  immediate invocations still reject it.
- `consteval_only_p (VAR)` is true for a constexpr variable whose
  `DECL_INITIAL` names an immediate function (`find_immediate_fndecl_in`),
  so the existing consteval-only machinery applies: no varpool node or
  assembly, the DECL_EXPR is dropped, and "initialized with a consteval-only
  value" is given for a non-constexpr variable initialized from it. A bare
  `&fn` expression stays with "taking address of an immediate function".
- `store_init_value` also runs the consteval-only check before
  `cp_fully_fold_init`, and skips the fold when it fails, so `auto r = b;`
  gets one error, not an extra "taking address". The constant initializer of
  such a constexpr variable is not passed to `cp_fully_fold_init` (to
  `cp_fold_immediate_r`) at all.
- cp-gimplify: `cp_fold_immediate_r` does not walk the initializer of a
  consteval-only block variable. A leftover ADDR_EXPR/PTRMEM_CST of an
  immediate function in genericize (the folded value of such a variable)
  escalates or errors "consteval-only value outside an immediate function
  context" (`consteval_only_fn_ref_error_p`). A call through one is
  diagnosed at the call. A consteval-only variable that is still a direct
  operand (`return h;`, `f (h)` by value) is diagnosed too
  (`check_consteval_only_var_operands`). That also fixes an existing gimplify
  ICE for an object with an info member returned by value. The location
  wrapper's location is moved onto a folded pointer to an immediate function,
  so errors point at the use.
- Semantics chosen: a call through such a variable (`b (1)`, `h.fp (i)`,
  `(O{}.*pm) ()`) is treated like a direct call of the consteval function,
  i.e. an immediate invocation. It is fine at run time when it is a constant
  expression and is an error (or escalates) otherwise. Any other run-time use
  (copying the pointer or the object, passing it, taking its address) is an
  error. `int m = b (1);` at namespace scope is constant initialization.
- Not done: a template argument from such a variable (`call<b> ()`;
  `call<plus1> ()` works). `convert_nontype_argument` evaluates with no
  object, so the result is still rejected.

## Per-instantiation decorators may inject outside their class 2026-12-04

User decision (2026-12-02, restated 2026-12-04): a decorator that runs per
instantiation of a class template (or per specialization of a function or
variable template) may inject outside its own class: into a namespace
through the default target, `queue_injection (ns, seq)` (in an on_finalize
metafunction this is define_outside), or `define_outside (ts, ns)`. This is
allowed by default, without `-fdecorator-eager-instantiation`.

Timing is the user's responsibility: if instantiating X changes the
definition of an entity unrelated to X and the program depends on that
change, the program is ill-formed, no diagnostic required. No extra
warning is given. GCC's existing "specialization of ... after
instantiation" error within one translation unit is unchanged.

- `cp_spec_define_outside_ok` and its error ("a decorator that runs per
  instantiation may only change its own class: 'define_outside' for a
  specialization needs '-fdecorator-eager-instantiation'", with the note
  "use a partial specialization and 'std::meta::annotate'") are removed,
  with their three call sites (`cp_metaclass_run_thens`,
  `cp_decorator_apply_open` kind 3, the discard of a member of a class
  template). The location kept only for that error in
  `cp_metaclass_run_thens`'s deferred define_outside list is dropped.
- `-fdecorator-eager-instantiation` stays (default off) and gates only the
  three early-instantiation hooks; its `c.opt` help no longer mentions
  namespace injection.
- Tests: `annotate-inject-neg.C`, `member-template-neg.C`,
  `merge6-own-class-neg.C`, `neg-decorator-result.C` now accept the
  injection and use the injected entity after the instantiation (their
  other errors stay); new `per-inst-inject-outside.C` (define_outside
  after the template-head and from on_instantiation, namespace
  queue_injection with the default target and an explicit namespace, all
  without the flag). The annotate tests are unchanged.
