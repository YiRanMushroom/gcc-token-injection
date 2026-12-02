// C++ layer for native metafunctions with the structured interface.
//
// Built only on token_injection_native.h: the boundary to the compiler
// stays the C table and integer handles; nothing here crosses it.  C++17,
// no dependency on <meta> or on the compiler that builds the library.
//
//   (a) tin::info, tin::token, tin::token_sequence wrap handles; free
//       functions with the names and semantics of std::meta
//       (identifier_of, type_of, members_of, is_class_type, ...); building
//       with  seq += "text"  (lexed, no preprocessing) and  seq += info
//       (an entity token).
//   (b) tin::typed: handles whose kind says what they reflect and offers
//       only the queries that make sense for it, kinds composed from
//       abilities, checked narrowing with try_into<K>() (in the style of
//       metalib).
//
// A native function:
//
//   extern "C" tin_result my_macro (const tin_api *api, tin_seq args,
//                                   tin_seq *result)
//   {
//     return tin::run (api, args, result, [] (tin::token_sequence in) {
//       tin::token_sequence out;
//       ...
//       return out;
//     });
//   }
//
// tin::run checks the version of the table, makes the API current for the
// call, and turns a C++ exception (tin::exception for a failed query) into
// { false, message }, which the compiler throws as std::meta::exception.

#ifndef TOKEN_INJECTION_NATIVE_HPP
#define TOKEN_INJECTION_NATIVE_HPP

#include "token_injection_native.h"

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace tin {

class exception : public std::runtime_error
{
public:
  using std::runtime_error::runtime_error;
};

namespace detail {

inline thread_local const tin_api *current = nullptr;

inline const tin_api &
api ()
{
  if (!current)
    throw exception ("tin: no structured native call is running");
  return *current;
}

[[noreturn]] inline void
fail (const char *what)
{
  const char *e = api ().last_error ();
  throw exception (e ? e : what);
}

inline std::string_view
str (const char *s, const char *what)
{
  if (!s)
    fail (what);
  return s;
}

} // namespace detail

// ---------------------------------------------------------------------------
// (a) Handles and std::meta names.

/// A reflection.  The null info (handle 0) is what token::entity gives for
/// a token that is not an entity token.
class info
{
  tin_info h_ = 0;

public:
  info () = default;
  explicit info (tin_info h) : h_ (h) { }
  tin_info handle () const { return h_; }
  explicit operator bool () const { return h_ != 0; }
};

inline std::string_view
identifier_of (info r)
{ return detail::str (detail::api ().identifier_of (r.handle ()), "identifier_of"); }

inline std::string_view
display_string_of (info r)
{ return detail::str (detail::api ().display_string_of (r.handle ()), "display_string_of"); }

inline bool has_identifier (info r) { return detail::api ().has_identifier (r.handle ()); }
inline bool is_type (info r) { return detail::api ().is_type (r.handle ()); }
inline bool is_class_type (info r) { return detail::api ().is_class_type (r.handle ()); }
inline bool is_namespace (info r) { return detail::api ().is_namespace (r.handle ()); }
inline bool is_function (info r) { return detail::api ().is_function (r.handle ()); }
inline bool is_variable (info r) { return detail::api ().is_variable (r.handle ()); }
inline bool is_nonstatic_data_member (info r)
{ return detail::api ().is_nonstatic_data_member (r.handle ()); }
inline bool is_class_member (info r) { return detail::api ().is_class_member (r.handle ()); }

namespace detail {

inline info
info_or_throw (tin_info h, const char *what)
{
  if (!h)
    fail (what);
  return info (h);
}

inline std::vector<info>
members (uint32_t (*f) (tin_info, tin_info *, uint32_t), info r,
         const char *what)
{
  uint32_t n = f (r.handle (), nullptr, 0);
  if (n == UINT32_MAX)
    fail (what);
  std::vector<tin_info> hs (n);
  f (r.handle (), hs.data (), n);
  std::vector<info> out;
  out.reserve (n);
  for (tin_info h : hs)
    out.push_back (info (h));
  return out;
}

} // namespace detail

inline info type_of (info r)
{ return detail::info_or_throw (detail::api ().type_of (r.handle ()), "type_of"); }
inline info parent_of (info r)
{ return detail::info_or_throw (detail::api ().parent_of (r.handle ()), "parent_of"); }
inline info dealias (info r)
{ return detail::info_or_throw (detail::api ().dealias (r.handle ()), "dealias"); }

/// Access is unchecked (what std::meta::access_context::unchecked() gives).
inline std::vector<info> members_of (info r)
{ return detail::members (detail::api ().members_of, r, "members_of"); }
inline std::vector<info> nonstatic_data_members_of (info r)
{
  return detail::members (detail::api ().nonstatic_data_members_of, r,
                          "nonstatic_data_members_of");
}

/// The values of std::meta::token_kind.
enum class token_kind
{ identifier, keyword, literal, punctuator, annotation, unknown };

class token
{
  tin_token h_ = 0;

public:
  token () = default;
  explicit token (tin_token h) : h_ (h) { }
  tin_token handle () const { return h_; }

  token_kind kind () const
  {
    int32_t k = detail::api ().token_kind (h_);
    if (k < 0)
      detail::fail ("token_kind");
    return static_cast<token_kind> (k);
  }
  /// The spelling of an ordinary token; nothing for a bound element.
  std::optional<std::string_view> spelling () const
  {
    if (const char *s = detail::api ().token_spelling (h_))
      return std::string_view (s);
    return std::nullopt;
  }
  /// The reflection behind an entity token; the null info otherwise.
  info entity () const { return info (detail::api ().token_entity (h_)); }
  /// The constant of a value token as text; nothing otherwise.
  std::optional<std::string_view> value_text () const
  {
    if (const char *s = detail::api ().token_value_text (h_))
      return std::string_view (s);
    return std::nullopt;
  }
};

class token_sequence
{
  tin_seq h_;

public:
  /// A new, empty sequence.
  token_sequence () : h_ (detail::api ().seq_new ()) { }
  explicit token_sequence (tin_seq h) : h_ (h) { }
  tin_seq handle () const { return h_; }

  std::size_t size () const { return detail::api ().seq_size (h_); }
  bool empty () const { return size () == 0; }
  token operator[] (std::size_t i) const
  {
    tin_token t = detail::api ().seq_at (h_, static_cast<uint32_t> (i));
    if (!t)
      detail::fail ("seq_at");
    return token (t);
  }

  class iterator
  {
    const token_sequence *s_;
    std::size_t i_;

  public:
    iterator (const token_sequence *s, std::size_t i) : s_ (s), i_ (i) { }
    token operator* () const { return (*s_)[i_]; }
    iterator &operator++ () { ++i_; return *this; }
    bool operator!= (const iterator &o) const { return i_ != o.i_; }
    bool operator== (const iterator &o) const { return i_ == o.i_; }
  };
  iterator begin () const { return iterator (this, 0); }
  iterator end () const { return iterator (this, size ()); }

  /// Text, lexed without preprocessing.
  token_sequence &operator+= (const char *text)
  {
    if (!detail::api ().seq_append_text (h_, text))
      detail::fail ("seq_append_text");
    return *this;
  }
  token_sequence &operator+= (const std::string &text)
  { return *this += text.c_str (); }
  token_sequence &operator+= (std::string_view text)
  { return *this += std::string (text); }
  /// An entity token for the reflection.
  token_sequence &operator+= (info r)
  {
    if (!detail::api ().seq_append_entity (h_, r.handle ()))
      detail::fail ("seq_append_entity");
    return *this;
  }
  /// Tokens as they are (bound elements stay bound elements).
  token_sequence &operator+= (const token_sequence &o)
  {
    if (!detail::api ().seq_append_seq (h_, o.h_))
      detail::fail ("seq_append_seq");
    return *this;
  }
  token_sequence &operator+= (token t)
  {
    if (!detail::api ().seq_append_token (h_, t.handle ()))
      detail::fail ("seq_append_token");
    return *this;
  }
};

/// The body of a structured native function: checks that the compiler
/// provides at least version REQUIRED of the table, runs F (token_sequence
/// -> token_sequence) and stores its result, or reports the message of an
/// exception as the failure.
template <uint32_t Required = TIN_API_VERSION, class F>
tin_result
run (const tin_api *api, tin_seq args, tin_seq *result, F &&f)
{
  static thread_local std::string message;
  if (!api || api->version < Required)
    {
      message = "the native library needs version "
                + std::to_string (Required)
                + " of the structured interface; the compiler provides "
                + std::to_string (api ? api->version : 0);
      return { false, message.c_str () };
    }
  const tin_api *saved = detail::current;
  detail::current = api;
  try
    {
      token_sequence out = f (token_sequence (args));
      *result = out.handle ();
      detail::current = saved;
      return { true, nullptr };
    }
  catch (const std::exception &e)
    {
      message = e.what ();
    }
  catch (...)
    {
      message = "unknown exception in a native function";
    }
  detail::current = saved;
  return { false, message.c_str () };
}

// ---------------------------------------------------------------------------
// (b) The typed layer.

namespace typed {

/// The result of a checked operation: a value or a message.
template <class T>
class result
{
  std::optional<T> v_;
  std::string error_;

public:
  result (T v) : v_ (std::move (v)) { }
  static result failure (std::string msg)
  {
    result r;
    r.error_ = std::move (msg);
    return r;
  }
  bool has_value () const { return v_.has_value (); }
  explicit operator bool () const { return has_value (); }
  const std::string &error () const { return error_; }
  /// The value; throws tin::exception with the message otherwise.
  const T &unwrap () const
  {
    if (!v_)
      throw exception (error_);
    return *v_;
  }
  T unwrap_or (T other) const { return v_ ? *v_ : other; }

private:
  result () = default;
};

template <template <class> class... Abilities>
class kind;

/// Any reflection, of no particular kind: narrow it with try_into<K>().
class handle
{
protected:
  info r_;

public:
  handle () = default;
  explicit handle (info r) : r_ (r) { }
  info get_info () const { return r_; }

  template <class K>
  result<K> try_into () const { return K::try_from (*this); }
  template <class K>
  K into () const { return try_into<K> ().unwrap (); }
};

namespace detail {

template <template <class> class A>
struct tag { };

template <template <class> class A, template <class> class... Bs>
constexpr bool contains = (std::is_same_v<tag<A>, tag<Bs>> || ...);

template <class Ability>
void first_unmet (std::string &unmet, info r)
{
  if constexpr (!std::is_same_v<std::remove_cv_t<decltype (Ability::requirement)>,
                                std::nullptr_t>)
    if (unmet.empty () && !Ability::check (r))
      unmet = "reflection '" + std::string (display_string_of (r))
              + "' is not " + Ability::requirement;
}

} // namespace detail

/// A kind: a handle plus abilities, each a CRTP base contributing member
/// functions and, optionally, a requirement (check and requirement text).
/// A kind converts implicitly to any kind with a subset of its abilities.
template <template <class> class... Abilities>
class kind : public handle, public Abilities<kind<Abilities...>>...
{
  template <template <class> class...>
  friend class kind;
  struct unchecked { };
  kind (unchecked, info r) : handle (r) { }

public:
  kind () = default;

  template <template <class> class... Others,
            class = std::enable_if_t<(detail::contains<Abilities, Others...>
                                      && ...)>>
  kind (const kind<Others...> &other) : handle (other.get_info ()) { }

  static bool holds (info r) { return (Abilities<kind>::check (r) && ...); }

  static result<kind> try_from (const handle &h)
  {
    std::string unmet;
    (detail::first_unmet<Abilities<kind>> (unmet, h.get_info ()), ...);
    if (!unmet.empty ())
      return result<kind>::failure (unmet);
    return kind (unchecked{}, h.get_info ());
  }
  static kind from (const handle &h) { return try_from (h).unwrap (); }

  /// For K::try_from (handle) and seq += k (an entity token).
  operator info () const { return r_; }
};

template <class K>
result<K> try_make (info r) { return K::try_from (handle (r)); }
template <class K>
K make (info r) { return K::from (handle (r)); }

// Abilities.  Each is template <class Self> struct X: member functions on
// the handle, plus static check(info) and requirement (nullptr when X has
// no requirement).
namespace ability {

template <class Self> struct displayable;
template <class Self> struct identifiable;
template <class Self> struct parented;
template <class Self> struct typed_entity;
template <class Self> struct type_entity;
template <class Self> struct class_record;
template <class Self> struct class_member;
template <class Self> struct nonstatic_data;
template <class Self> struct function_entity;
template <class Self> struct namespace_entity;

} // namespace ability

using type = kind<ability::displayable, ability::identifiable,
                  ability::parented, ability::type_entity>;
using class_type = kind<ability::displayable, ability::identifiable,
                        ability::parented, ability::type_entity,
                        ability::class_record>;
using data_member = kind<ability::displayable, ability::identifiable,
                         ability::parented, ability::typed_entity,
                         ability::class_member, ability::nonstatic_data>;
using member_function = kind<ability::displayable, ability::identifiable,
                             ability::parented, ability::typed_entity,
                             ability::class_member, ability::function_entity>;
using namespace_ = kind<ability::displayable, ability::identifiable,
                        ability::parented, ability::namespace_entity>;

namespace ability {

#define TIN_SELF (static_cast<const Self &> (*this).get_info ())

// Kinds named in the bodies below are completed later: D<K> makes the use
// dependent on Self, so it is looked at when the body is instantiated.
template <class Self, class T> struct dependent { using type = T; };
#define TIN_DEP template <class T> using D = typename dependent<Self, T>::type;

template <class Self>
struct displayable
{
  static bool check (info) { return true; }
  static constexpr std::nullptr_t requirement = nullptr;
  std::string_view get_display_string () const
  { return display_string_of (TIN_SELF); }
};

template <class Self>
struct identifiable
{
  static bool check (info) { return true; }
  static constexpr std::nullptr_t requirement = nullptr;
  bool has_identifier () const { return tin::has_identifier (TIN_SELF); }
  result<std::string_view> try_get_identifier () const
  {
    if (!tin::has_identifier (TIN_SELF))
      return result<std::string_view>::failure (
        "reflection '" + std::string (display_string_of (TIN_SELF))
        + "' has no identifier");
    return identifier_of (TIN_SELF);
  }
  std::string_view get_identifier () const
  { return try_get_identifier ().unwrap (); }
};

template <class Self>
struct parented
{
  static bool check (info) { return true; }
  static constexpr std::nullptr_t requirement = nullptr;
  result<handle> try_get_parent () const
  {
    tin_info p = tin::detail::api ().parent_of (TIN_SELF.handle ());
    if (!p)
      return result<handle>::failure (
        "reflection '" + std::string (display_string_of (TIN_SELF))
        + "' has no parent");
    return handle (info (p));
  }
  handle get_parent () const { return try_get_parent ().unwrap (); }
};

template <class Self>
struct typed_entity
{
  TIN_DEP
  static bool check (info) { return true; }
  static constexpr std::nullptr_t requirement = nullptr;
  D<typed::type> get_type () const
  { return make<D<typed::type>> (type_of (TIN_SELF)); }
};

template <class Self>
struct type_entity
{
  TIN_DEP
  static bool check (info r) { return is_type (r); }
  static constexpr const char *requirement = "a type";
  D<typed::type> get_dealiased () const
  { return make<D<typed::type>> (dealias (TIN_SELF)); }
};

template <class Self>
struct class_record
{
  TIN_DEP
  static bool check (info r) { return is_class_type (r); }
  static constexpr const char *requirement = "a class type";
  /// Members of kind K (those for which K::holds), in declaration order.
  template <class K = handle>
  std::vector<K> get_members () const
  {
    std::vector<K> out;
    for (info m : members_of (TIN_SELF))
      if constexpr (std::is_same_v<K, handle>)
        out.push_back (handle (m));
      else if (K::holds (m))
        out.push_back (make<K> (m));
    return out;
  }
  std::vector<D<data_member>> get_data_members () const
  {
    std::vector<D<data_member>> out;
    for (info m : nonstatic_data_members_of (TIN_SELF))
      out.push_back (make<D<data_member>> (m));
    return out;
  }
};

template <class Self>
struct class_member
{
  TIN_DEP
  static bool check (info r) { return is_class_member (r); }
  static constexpr const char *requirement = "a class member";
  D<typed::class_type> get_class () const
  {
    return make<D<typed::class_type>> (parent_of (TIN_SELF));
  }
};

template <class Self>
struct nonstatic_data
{
  static bool check (info r) { return is_nonstatic_data_member (r); }
  static constexpr const char *requirement = "a non-static data member";
};

template <class Self>
struct function_entity
{
  static bool check (info r) { return is_function (r); }
  static constexpr const char *requirement = "a function";
};

template <class Self>
struct namespace_entity
{
  static bool check (info r) { return is_namespace (r); }
  static constexpr const char *requirement = "a namespace";
  template <class K = handle>
  std::vector<K> get_members () const
  {
    std::vector<K> out;
    for (info m : members_of (TIN_SELF))
      if constexpr (std::is_same_v<K, handle>)
        out.push_back (handle (m));
      else if (K::holds (m))
        out.push_back (make<K> (m));
    return out;
  }
};

#undef TIN_SELF
#undef TIN_DEP

} // namespace ability
} // namespace typed
} // namespace tin

#endif // TOKEN_INJECTION_NATIVE_HPP
