// X2 decorators round 2 exit — @registered on variables: the written variable is a prototype that gets no storage and whose initializer never runs; the decorator re-emits it and emits a registration entry (namespace scope, static data member, block scope)
// { dg-do run }
// { dg-skip-if "needs std::meta::remove (open-entity)" { *-*-* } }
// { dg-options "-std=c++26 -fmetaclass" }

#include <meta>
#include <cstdio>
#include <cstring>

using seq = std::meta::token_sequence;

struct entry {
  const char* name;
  int* value;
  entry* next;
  static inline entry* head = nullptr;
  entry(const char* n, int* v) : name(n), value(v), next(head) { head = this; }
};

consteval seq registered(std::meta::info v) {
  auto name = identifier_of(v);
  return ^^{
    \(declaration_tokens_of(v))
    inline entry \(std::meta::id("reg_", name)){\(std::meta::str_lit(name)), &\(std::meta::id(name))};
  };
}

int initializations = 0;
int counted() { return ++initializations; }

@registered int verbose = 1;
@registered int level = counted() + 2;      // counted() runs once: for the real variable only

// The decorator sees the variable's type and name.
consteval seq widened(std::meta::info v) {
  if (type_of(v) != ^^int) throw "not an int";
  if (is_static_member(v))
    return ^^{ static long \(std::meta::id(identifier_of(v))); };
  return ^^{ long \(std::meta::id(identifier_of(v))) = 1L << 40; };
}
@widened int big = 0;
static_assert(sizeof(big) == sizeof(long));

struct Config {
  // A static data member.
  @widened static int limit;
};
long Config::limit = 7;

int block() {
  // At block scope: the prototype's initializer is not evaluated either.
  @widened int local = counted();
  return local == (1L << 40);
}

int main() {
  int n = 0;
  for (entry* e = entry::head; e; e = e->next) {
    std::printf("%s=%d\n", e->name, *e->value);
    ++n;
  }
  if (n != 2 or verbose != 1 or level != 3) __builtin_abort();
  if (initializations != 1) __builtin_abort();
  if (big != (1L << 40) or Config::limit != 7) __builtin_abort();
  if (not block() or initializations != 1) __builtin_abort();
}
// { dg-output "level=3\[^\n\]*\nverbose=1" }
