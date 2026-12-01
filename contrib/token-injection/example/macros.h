// Native metafunctions of the example.  A translation unit that uses them
// needs only these declarations; the definitions are in the library given
// with -fnative-macro-lib=.
#include <string_view>

// "path" -> one string literal token with the content of that file.
std::string_view embed_file (std::string_view tokens_text);

// a b c -> int get_a() const { return a; } ...
std::string_view make_getters (std::string_view tokens_text);
