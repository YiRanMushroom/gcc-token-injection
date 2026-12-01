// P4380R1: \(e) is dispatched on the type and value of e.
// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }

#include <meta>
#include <string_view>
using std::meta::info;

constexpr info seq = ^^{ a , b };
constexpr info none = ^^{ };

// A token sequence: its tokens, in place.
static_assert (^^{ f ( \(seq) ) } == ^^{ f ( a , b ) });
static_assert (^^{ \(none) x \(none) } == ^^{ x });
static_assert (^^{ \(seq) \(seq) } != ^^{ a , ba , b });
static_assert (^^{ \(^^{ \(^^{ deep }) }) } == ^^{ deep });

// Any other reflection: one token.
static_assert (^^{ \(^^int) } != ^^{ int });
static_assert (^^{ \(^^int) } == ^^{ \(^^int) });
static_assert (^^{ \(^^int) } != ^^{ \(^^long) });
static_assert (^^{ \(^^::) } != none);
static_assert (^^{ \(info{}) } != none);

// Anything else: one token that is the value.
static_assert (^^{ \(42) } == ^^{ 42 });
static_assert (^^{ \(40 + 2) } == ^^{ 42 });
static_assert (^^{ \(42) } != ^^{ 42u });
static_assert (^^{ \(42u) } == ^^{ 42u });
static_assert (^^{ \('c') } == ^^{ 'c' });
static_assert (^^{ \(1.5) } == ^^{ 1.5 });
static_assert (^^{ \("a\"b\n") } == ^^{ "a\"b\012" });
static_assert (^^{ \(std::string_view ("hi")) } == ^^{ "hi" });
enum E { e0, e1 };
static_assert (^^{ \(e1) } == ^^{ \(e1) });
static_assert (^^{ \(e1) } != ^^{ 1 });
static_assert (^^{ \(true) } != ^^{ true });	// a value, not the keyword

// The same expression, decided when it is evaluated.
consteval info pick (bool b) { return b ? seq : ^^int; }
consteval info wrap (bool b) { return ^^{ < \(pick (b)) > }; }
static_assert (wrap (true) == ^^{ < a , b > });
static_assert (wrap (false) == ^^{ < \(^^int) > });
