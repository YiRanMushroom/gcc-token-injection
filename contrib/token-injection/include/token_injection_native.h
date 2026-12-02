/* Structured interface for native metafunctions (std::meta::native_call).

   A native metafunction with this interface is

     tin_result fn (const tin_api *api, tin_seq args, tin_seq *result);

   (extern "C" or C++ linkage; the compiler chooses the interface by the
   declared signature of fn).  It receives its argument as a token sequence
   handle, asks questions through API, builds a new sequence and stores its
   handle in *RESULT, and returns { 1, NULL } on success or { 0, message }
   on failure (the message becomes a std::meta::exception).

   Everything that crosses the boundary is plain C: the table of function
   pointers below, fixed-width integers and NUL-terminated strings.  No C++
   type and no type of <meta> is involved, so a library can be built by any
   compiler or language with the C ABI of the host.

   Handles.  Tokens, token sequences and reflections are handles: small
   integers indexing a table that the compiler builds for ONE call of the
   native function.  0 is never a valid handle.  The compiler keeps every
   object behind a handle alive until the call returns and then discards
   the table; handles must not be kept from one call to the next.  A handle
   that is not valid for the call (or of the wrong kind) is rejected: the
   function returns 0 / NULL and, when the native function returns, the
   compiler reports an error at the call.

   Strings returned by the compiler are owned by it and live until the call
   returns.

   Failures with the meaning of std::meta (identifier_of of something that
   has no identifier, type_of of a namespace, ...) are not errors of the
   compiler: the function returns 0 / NULL and last_error gives the message
   std::meta::exception would carry.  */

#ifndef TOKEN_INJECTION_NATIVE_H
#define TOKEN_INJECTION_NATIVE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The version of the table described here.  A compiler that provides a
   newer version provides every member of the older ones, in the same
   place; new members are only appended.  */
#define TIN_API_VERSION 1u

typedef uint32_t tin_handle;
typedef tin_handle tin_seq;    /* a token sequence */
typedef tin_handle tin_token;  /* one token */
typedef tin_handle tin_info;   /* a reflection */

/* What a structured native function returns; the same layout as
   std::meta::native_result.  */
typedef struct tin_result
{
#ifdef __cplusplus
  bool ok;
#else
  _Bool ok;
#endif
  const char *text;  /* failure message (ok == 0); ignored otherwise */
} tin_result;

/* token_kind: the values of std::meta::token_kind.  An entity token
   (an interpolated reflection, \(^^T)), a value token (\(42)) and other
   bound elements are TIN_TOKEN_ANNOTATION.  */
enum
{
  TIN_TOKEN_IDENTIFIER = 0,
  TIN_TOKEN_KEYWORD = 1,
  TIN_TOKEN_LITERAL = 2,
  TIN_TOKEN_PUNCTUATOR = 3,
  TIN_TOKEN_ANNOTATION = 4,
  TIN_TOKEN_UNKNOWN = 5
};

typedef struct tin_api
{
  uint32_t version;  /* TIN_API_VERSION of the compiler */
  uint32_t size;     /* sizeof (tin_api) of the compiler */

  /* Token level.  */
  uint32_t (*seq_size) (tin_seq s);
  tin_token (*seq_at) (tin_seq s, uint32_t i);   /* 0 if i >= size */
  int32_t (*token_kind) (tin_token t);           /* TIN_TOKEN_*, -1 */
  /* The spelling of an ordinary token; NULL for a bound element.  */
  const char *(*token_spelling) (tin_token t);
  /* The reflection behind an entity token; 0 for any other token.  */
  tin_info (*token_entity) (tin_token t);
  /* The constant of a value token as source text (42, 1.5e+0, ...); NULL
     for any other token.  */
  const char *(*token_value_text) (tin_token t);

  /* Reflection level: the names and semantics of std::meta.  Predicates
     return 1 or 0.  */
  const char *(*identifier_of) (tin_info r);
  const char *(*display_string_of) (tin_info r);
  int32_t (*has_identifier) (tin_info r);
  int32_t (*is_type) (tin_info r);
  int32_t (*is_class_type) (tin_info r);
  int32_t (*is_namespace) (tin_info r);
  int32_t (*is_function) (tin_info r);
  int32_t (*is_variable) (tin_info r);
  int32_t (*is_nonstatic_data_member) (tin_info r);
  int32_t (*is_class_member) (tin_info r);
  tin_info (*type_of) (tin_info r);
  tin_info (*parent_of) (tin_info r);
  tin_info (*dealias) (tin_info r);
  /* The members (access unchecked) in std::meta order: the number of
     them is returned, the first min (count, cap) are stored in OUT (which
     may be NULL when CAP is 0).  UINT32_MAX after a failure.  */
  uint32_t (*members_of) (tin_info r, tin_info *out, uint32_t cap);
  uint32_t (*nonstatic_data_members_of) (tin_info r, tin_info *out,
                                         uint32_t cap);

  /* Building a result.  The append functions return 1, or 0 after a
     failure.  */
  tin_seq (*seq_new) (void);
  /* TEXT is lexed (no preprocessing) and appended.  */
  int32_t (*seq_append_text) (tin_seq s, const char *text);
  /* An entity token standing for the reflection R.  */
  int32_t (*seq_append_entity) (tin_seq s, tin_info r);
  /* The tokens of OTHER, or the token T, as they are: bound elements stay
     bound elements.  */
  int32_t (*seq_append_seq) (tin_seq s, tin_seq other);
  int32_t (*seq_append_token) (tin_seq s, tin_token t);

  /* The message of the last failure of a call above (std::meta meaning or
     invalid handle), or NULL if there was none.  */
  const char *(*last_error) (void);
} tin_api;

/* The signature of a structured native function.  */
typedef tin_result tin_native_fn (const tin_api *api, tin_seq args,
                                  tin_seq *result);

#ifdef __cplusplus
}
#endif

#endif /* TOKEN_INJECTION_NATIVE_H */
