// { dg-do compile { target c++26 } }
// { dg-additional-options "-freflection -ftoken-injection" }
// __builtin_meta_hash: FNV-1a 64 of the mangling of the reflection as a
// template argument, from "Dm" to its closing "E", mangled afresh.  The
// expected values are Clang's (the same function there).

#include <meta>

#if !__has_builtin (__builtin_meta_hash)
#error "__builtin_meta_hash"
#endif

namespace ns { struct S { int mem; }; void fn (int); }
struct [[=1, =2]] A {};
using I = int;

static_assert (__builtin_meta_hash (^^int) == 0x6602e6ff9fab351fULL);		// DmtyiE
static_assert (__builtin_meta_hash (^^ns) == 0xea3cdb885dc94b51ULL);		// Dmns2nsE
static_assert (__builtin_meta_hash (^^ns::S::mem) == 0xacd69cd6b9aa52bfULL);	// Dmdm2ns1S3memE
static_assert (__builtin_meta_hash (^^ns::fn) == 0x24461edafe04ad76ULL);	// DmfnN2ns2fnEiE
static_assert (__builtin_meta_hash (std::meta::reflect_constant (42))
	       == 0x9b814aa047681eb3ULL);					// DmvlLi42EE
static_assert (__builtin_meta_hash (std::meta::info {}) == 0);

// Kinds without a stable mangling hash "Dm" + kind tag + "E".
static_assert (__builtin_meta_hash (std::meta::annotations_of (^^A)[0])
	       == 0xb1661b1ed9141bc8ULL);					// DmanE
static_assert (__builtin_meta_hash (std::meta::annotations_of (^^A)[1])
	       == 0xb1661b1ed9141bc8ULL);
static_assert (__builtin_meta_hash ((^^{ a b })._M_info ())
	       == 0x41a84a1e9a08c19aULL);					// DmtsE

// Equal reflections give equal hashes; an alias is a different reflection.
constexpr std::meta::info r = ^^ns::S;
static_assert (__builtin_meta_hash (r) == __builtin_meta_hash (^^ns::S));
static_assert (__builtin_meta_hash (^^I) != __builtin_meta_hash (^^int));
static_assert (__builtin_meta_hash (std::meta::dealias (^^I))
	       == __builtin_meta_hash (^^int));

static_assert (sizeof (__builtin_meta_hash (^^int)) == sizeof (std::size_t));
auto p = &__builtin_meta_hash;	// { dg-error "must be directly called" }
