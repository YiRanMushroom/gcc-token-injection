// The macro library: run-time code that the compiler loads and calls.
#include "macros.h"
#include <fstream>
#include <sstream>
#include <string>

// The compiler copies the result right after the call returns, so one
// buffer per function is enough.
native_result
embed_file (const char *tokens_text)
{
  static std::string out;
  // The argument is one string literal token: strip the quotes.
  std::string text (tokens_text);
  if (text.size () < 2 || text.front () != '"' || text.back () != '"')
    {
      out = "embed_file: expected one string literal, got: " + text;
      return { false, out.c_str () };
    }
  std::string path = text.substr (1, text.size () - 2);
  std::ifstream in (path, std::ios::binary);
  if (!in)
    {
      out = "embed_file: cannot open " + path;
      return { false, out.c_str () };
    }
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
  return { true, out.c_str () };
}

native_result
make_getters (const char *tokens_text)
{
  static std::string out;
  out.clear ();
  std::istringstream names {std::string (tokens_text)};
  for (std::string name; names >> name;)
    out += "int get_" + name + "() const { return " + name + "; }\n";
  return { true, out.c_str () };
}
