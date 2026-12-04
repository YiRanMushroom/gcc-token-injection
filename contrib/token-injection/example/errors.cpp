// Not part of the program: compiled by the tests of the structured
// interface's error paths, one case per -DCASE=n, each expecting a compile
// error with a given message.
#include <meta>
#include "macros.h"

#if CASE == 1
// The typed layer's checked narrowing: not a class type.
constexpr auto t = std::meta::native_call (^^describe_fields, ^^{ \(^^int) });
#elif CASE == 2
// The library needs a newer table than the compiler provides.
constexpr auto t = std::meta::native_call (^^needs_v99, ^^{ x });
#elif CASE == 3
// An invalid handle is rejected with an error.
constexpr auto t = std::meta::native_call (^^bad_handle, ^^{ x });
#elif CASE == 4
// Diagnostics at the tokens of the argument, where they are written:
// errors.cpp:19:71 (beta) error, 19:65 (alpha) warning, 19:76 (gamma) note.
constexpr auto t = std::meta::native_call (^^report_second, ^^{ alpha beta gamma });
#elif CASE == 5
// A gtl::native::token_error is reported at its token: errors.cpp:22:61.
constexpr auto t = std::meta::native_call (^^read_text, ^^{ "no-such-file.txt" });
#endif
