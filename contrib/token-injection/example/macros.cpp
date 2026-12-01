// The macro library: run-time code that the compiler loads and calls.
#include "macros.h"
#include <fstream>
#include <sstream>
#include <string>

// The compiler reads the result right after the call returns, so one
// buffer per function is enough.
std::string_view
embed_file (std::string_view tokens_text)
{
  static std::string out;
  // The argument is one string literal token: strip the quotes.
  std::string path (tokens_text.substr (1, tokens_text.size () - 2));
  std::ifstream in (path, std::ios::binary);
  std::stringstream content;
  content << in.rdbuf ();
  out = "\"";
  for (char c : content.str ())
    switch (c)
      {
      case '\n': out += "\\n"; break;
      case '\r': break;
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      default: out += c;
      }
  out += '"';
  return out;
}

std::string_view
make_getters (std::string_view tokens_text)
{
  static std::string out;
  out.clear ();
  std::istringstream names {std::string (tokens_text)};
  for (std::string name; names >> name;)
    out += "int get_" + name + "() const { return " + name + "; }\n";
  return out;
}
