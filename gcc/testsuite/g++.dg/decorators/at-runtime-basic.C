// std::meta::at_runtime: statements queued from a consteval block, from a decorator and from a per-instantiation class decorator (once per specialization) run during dynamic initialization; names are looked up in the namespace of the code that queued them; the generated variable is not seen by members_of
// { dg-do run }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace std::meta;

std::vector<std::string> &registry() {
  static std::vector<std::string> r;
  return r;
}

consteval { at_runtime(^^{ registry().push_back("block"); }); }

consteval void registered_fin(info cls) {
  at_runtime(^^{
    registry().push_back(std::string("registered ")
			 + \(str_lit(display_string_of(cls))));
  });
}
consteval std::meta::decorator_result registered(std::meta::info) { return std::meta::on_finalize(^^registered_fin); }

@registered struct Alpha { };
@registered struct Beta { };

template <class T> @registered struct Box { T v; };
Box<int> bi;
Box<long> bl;
Box<int> bi2;

namespace ns {
  int hits = 0;
  consteval { at_runtime(^^{ ++hits; }); }
}

consteval bool no_generated() {
  for (info m : members_of(^^::, access_context::unchecked()))
    if (is_variable(m) && has_identifier(m)
	&& identifier_of(m).starts_with("__at_runtime"))
      return false;
  return true;
}
// Parsed after the variables of the calls above.
consteval { at_runtime(^^{ static_assert(no_generated()); }); }

int main() {
  std::vector<std::string> r = registry();
  std::sort(r.begin(), r.end());
  for (const std::string &s : r)
    std::printf("%s\n", s.c_str());
  if (r.size() != 5 || ns::hits != 1)
    __builtin_abort();
}
// { dg-output "block\[\r\n\]+registered Alpha\[\r\n\]+registered Beta\[\r\n\]+registered Box<int>\[\r\n\]+registered Box<long int>\[\r\n\]+" }
